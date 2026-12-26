#define _POSIX_C_SOURCE 200809L
#include "vm.h"
#ifndef DONUT_IOS
#include <arpa/inet.h>
#include <netdb.h>
#include <strings.h>
#include <sys/time.h>
#include <unistd.h>
#define MAX_MSG 1048576
static void drop(int *fd) {
  if (*fd >= 0)
    close(*fd);
  *fd = -1;
}
static void configure(int fd) {
  struct timeval tv = {5, 0};
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#ifdef SO_NOSIGPIPE
  int one = 1;
  setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
}
static void send_all(DoVM *v, const char *s) {
  size_t left = strlen(s);
  while (left) {
    int flags = 0;
#ifdef MSG_NOSIGNAL
    flags = MSG_NOSIGNAL;
#endif
    ssize_t n = send(v->peer, s, left, flags);
    if (n <= 0)
      error_at(v, "HTTP write failed");
    s += n;
    left -= n;
  }
}
// Accept a single text message per connection; no transfer codings.
static V *receive(DoVM *v, char *method, char *path) {
  V *buf = string_n(v, NULL, MAX_MSG);
  char *data = buf->str, *body = NULL;
  size_t used = 0, length = 0;
  bool known = false;
  while (used < MAX_MSG) {
    ssize_t n = recv(v->peer, data + used, MAX_MSG - used, 0);
    if (n < 0)
      error_at(v, "HTTP receive failed");
    if (!n)
      break;
    if (memchr(data + used, 0, n))
      error_at(v, "HTTP accepts text only");
    used += n;
    if (!body) {
      char *end = strstr(data, "\r\n\r\n");
      if (!end)
        continue;
      body = end + 4;
      *end = 0;
      if (method && sscanf(data, "%7s %1023s", method, path) != 2)
        error_at(v, "bad request");
      if (!method && strncmp(data, "HTTP/", 5))
        error_at(v, "bad response");
      for (char *h = data; (h = strstr(h, "\r\n"));) {
        h += 2;
        if (!strncasecmp(h, "Transfer-Encoding:", 18))
          error_at(v, "transfer encoding unsupported");
        if (!strncasecmp(h, "Content-Length:", 15)) {
          char *tail;
          unsigned long len = strtoul(h + 15, &tail, 10);
          if (known || tail == h + 15 || (*tail && *tail != '\r') ||
              len > MAX_MSG)
            error_at(v, "bad HTTP length");
          known = true;
          length = len;
        }
      }
      if (method)
        known = true;
    }
    if (known && used >= (size_t)(body - data) + length)
      break;
  }
  if (!body || (!known && used == MAX_MSG))
    error_at(v, "incomplete HTTP message");
  size_t have = used - (body - data);
  if (known && have < length)
    error_at(v, "short HTTP body");
  return string_n(v, body, known ? length : have);
}
static V *client(DoVM *v, const char *url, const char *payload) {
  if (v->peer >= 0 || strncmp(url, "http://", 7) || strpbrk(url, " \t\r\n") ||
      strlen(url) > 1500)
    error_at(v, "expected plain http:// URL outside a handler");
  url += 7;
  const char *path = strchr(url, '/');
  size_t n = path ? (size_t)(path - url) : strlen(url);
  if (!n || n > 255)
    error_at(v, "bad host");
  char host[256];
  memcpy(host, url, n);
  host[n] = 0;
  char *port = strchr(host, ':');
  if (port)
    *port++ = 0;
  struct addrinfo hints = {0}, *res = NULL;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_family = AF_INET;
  hints.ai_flags = AI_NUMERICSERV;
  if (getaddrinfo(host, port ? port : "80", &hints, &res))
    error_at(v, "cannot resolve host");
  for (struct addrinfo *p = res; p; p = p->ai_next) {
    int fd = socket(p->ai_family, p->ai_socktype, 0);
    if (fd < 0)
      continue;
    configure(fd);
    if (!connect(fd, p->ai_addr, p->ai_addrlen)) {
      v->peer = fd;
      break;
    }
    close(fd);
  }
  freeaddrinfo(res);
  if (v->peer < 0)
    error_at(v, "HTTP connection failed");
  char header[2048];
  snprintf(header, sizeof header,
           "%s %s HTTP/1.0\r\nHost: %.*s\r\nConnection: "
           "close\r\nContent-Length: %zu\r\n\r\n",
           payload ? "POST" : "GET", path ? path : "/", (int)n, url,
           payload ? strlen(payload) : 0);
  send_all(v, header);
  if (payload)
    send_all(v, payload);
  V *r = receive(v, NULL, NULL);
  drop(&v->peer);
  return r;
}
static V *serve(DoVM *v, V *x, int64_t count) {
  if (v->listener >= 0 || count < 0)
    error_at(v, "invalid server state");
  int fd = v->listener = socket(AF_INET, SOCK_STREAM, 0);
  int one = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  if (inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1)
    error_at(v, "invalid loopback address");
  addr.sin_port = htons(x->num);
  if (fd < 0 || bind(fd, (struct sockaddr *)&addr, sizeof addr) ||
      listen(fd, 8))
    error_at(v, "cannot listen on loopback");
  for (int64_t j = 0; !count || j < count; j++) {
    v->peer = accept(fd, NULL, NULL);
    if (v->peer < 0)
      error_at(v, "accept failed");
    configure(v->peer);
    char method[8], path[1024], key[1040], header[192];
    V *body = receive(v, method, path);
    snprintf(key, sizeof key, "%s %s", method, path);
    V *handler = lookup(x, key);
    V *result = handler ? handler : string(v, "Not found");
    if (result->type == FUNC) {
      push(v, body);
      result = invoke(v, result, NULL, 1, &body);
      v->sp--;
    }
    const char *text = as_text(v, result);
    snprintf(
        header, sizeof header,
        "HTTP/1.0 %s\r\nContent-Type: text/html; "
        "charset=utf-8\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
        handler ? "200 OK" : "404 Not Found", strlen(text));
    send_all(v, header);
    send_all(v, text);
    drop(&v->peer);
    collect(v);
  }
  drop(&v->listener);
  return newval(v, NIL);
}
#endif
void release_io(DoVM *v) {
  if (v->file) {
    fclose(v->file);
    v->file = NULL;
  }
#ifndef DONUT_IOS
  drop(&v->listener);
  drop(&v->peer);
#endif
}
V *http_native(DoVM *v, V *x, const char *s, int n, V **a) {
#ifndef DONUT_IOS
  if (!x && EQ(s, "Server") && n == 1) {
    int64_t port = as_int(v, a[0]);
    if (port < 1 || port > 65535)
      error_at(v, "invalid port");
    V *r = newval(v, SERVER);
    r->num = port;
    return r;
  }
  if (!x && EQ(s, "get") && n == 1)
    return client(v, as_text(v, a[0]), NULL);
  if (!x && EQ(s, "post") && n == 2)
    return client(v, as_text(v, a[0]), as_text(v, a[1]));
  if (x && x->type == SERVER) {
    if (EQ(s, "route") && n == 3) {
      const char *verb = as_text(v, a[0]), *path = as_text(v, a[1]);
      if ((!EQ(verb, "GET") && !EQ(verb, "POST")) || *path != '/' ||
          strlen(path) > 1023 || (a[2]->type != TEXT && a[2]->type != FUNC))
        error_at(v, "invalid route");
      char key[1040];
      snprintf(key, sizeof key, "%s %s", verb, path);
      bind_value(v, x, key, a[2]);
      return x;
    }
    if (EQ(s, "serve") && (n == 0 || n == 1))
      return serve(v, x, n ? as_int(v, a[0]) : 0);
  }
#else
  (void)x;
  (void)a;
#endif
  error_at(v, "unknown or unavailable call '%s' with %d arguments", s, n);
}
