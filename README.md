<p align="center">
  <img src="docs/banner.svg" width="100%" alt="Donut — C compiler and DoCode bytecode VM">
</p>

<p align="center">
  <a href="https://github.com/kkkik/Donut/actions/workflows/ci.yml"><img alt="Build and tests" src="https://img.shields.io/github/actions/workflow/status/kkkik/Donut/ci.yml?style=flat-square&amp;label=tests&amp;color=32ae97"></a>
  <a href="https://github.com/kkkik/Donut/stargazers"><img alt="GitHub stars" src="https://img.shields.io/github/stars/kkkik/Donut?style=flat-square&amp;color=fcac66"></a>
  <a href="https://github.com/kkkik/Donut/releases"><img alt="Release asset downloads" src="https://img.shields.io/github/downloads/kkkik/Donut/total?style=flat-square&amp;label=release%20downloads&amp;color=f05b80"></a>
  <img alt="C11" src="https://img.shields.io/badge/core-C11-6652a1?style=flat-square">
  <img alt="SwiftUI iOS 16+" src="https://img.shields.io/badge/SwiftUI-iOS%2016%2B-6652a1?style=flat-square">
</p>

<h1 align="center">لغة Donut</h1>

<p align="center" dir="rtl">
اكتب ملفًا صغيرًا، شغّله من الطرفية، أو حوّله إلى تعليمات يقرؤها مشغّل DoCode.<br>
مترجم وآلة افتراضية بلغة C ومحرر SwiftUI بواجهة عربية وإنجليزية.
</p>

<p align="center">
<a href="docs/SPEC.md">مواصفات اللغة</a> ·
<a href="examples/">الأمثلة</a> ·
<a href="docs/LIBRARY.md">المكتبة القياسية</a> ·
<a href="docs/IOS.md">تطبيق iOS</a>
</p>

## أول دقيقة مع Donut

من جذر المشروع على Linux أو macOS، تحتاج إلى GCC أو Clang وأداة Make. يستخدم اختبار الشبكة curl محليًا.

```sh
make
./donut run examples/hello.do
```

يعطي [المثال المرجعي](examples/hello.do) كلمة `Hello` من خمسة بايتات، دون سطر جديد.

```text
package Main

program is Main so:
    def<create> : Test: str "Hello",
    create -> print Text(Test)

so do Main->def:Test
```

تفتح `so:` جسم البرنامج. تبدأ `def<create>` الدالة، وتربط الجملة الأولى النص بالمتغير المحلي `Test`. تلحق `create ->` جملة الطباعة بالدالة. تنهي `so do` الجسم وتختار الدالة الوحيدة التي تعرّف `Test`. وثّقنا هذا التفسير في [المواصفات](docs/SPEC.md) كي يبقى المثال كما كُتب.

### تشغيل الملف المترجم

```sh
./donut build examples/hello.do
./docode examples/hello.dobc
```

ينتج أمر البناء ملفًا بجانب المصدر ويستبدل النسخة المترجمة السابقة. يقرأ DoCode ملف التعليمات وحده. لتجربة الأوامر دون كتابة `./` أضف مجلد المشروع إلى PATH في جلسة الطرفية.

```sh
export PATH="$PWD:$PATH"
donut repl
```

أدخل كل جملة في سطر مستقل في REPL. تحتفظ الجلسة بالمتغيرات والدوال. استخدم print لعرض النتيجة وCtrl+D للخروج.

```text
price: 12
count: int 3
print(price * count)
```

## ماذا تجرّب بعد ذلك؟

| المثال | أمر التجربة | ما تتعلمه |
|---|---|---|
| [المتغيرات](examples/variables.do) | `./donut run examples/variables.do` | حساب مجموع وإخراج قاموس JSON |
| [الكائنات](examples/objects.do) | `./donut run examples/objects.do` | عدّاد يرث طريقة تعدّل حقلًا خاصًا |
| [الطرفية](examples/terminal.do) | `./donut run examples/terminal.do Ada` | تمرير اسم أو طلبه من المستخدم |
| [الويب](examples/server.do) | `./donut run examples/server.do` | توليد HTML عربي ومسار لفحص الخدمة |
| [المثال الرسمي](examples/hello.do) | `./donut run examples/hello.do` | تعريف برنامج وتحديد نقطة دخوله |

بعد تشغيل السيرفر افتح [الصفحة المحلية](http://127.0.0.1:8787/) أو نفّذ الأمر التالي من طرفية ثانية. أوقف السيرفر باستخدام Ctrl+C.

```sh
curl http://127.0.0.1:8787/health
```

## من المصدر إلى التنفيذ

<img src="docs/pipeline.svg" width="100%" alt="Lexer → Parser → AST → Semantic analysis → IR → Bytecode → DoCode VM">

| الجزء | المصدر | المسؤولية |
|---|---|---|
| الواجهة الأمامية | [Lexer](src/lexer.c) و[Parser](src/parser.c) | تتبّع المواقع وبناء شجرة الجمل والتعبيرات |
| المترجم | [compiler.c](src/compiler.c) | فحص التعريفات ونقطة الدخول وتوليد تعليمات المكدس |
| صيغة الملف | [bytecode.c](src/bytecode.c) | كتابة وقراءة DOBC بالإصدار الأول |
| المشغّل | [vm.c](src/vm.c) و[heap.c](src/heap.c) | تفسير التعليمات وجمع الذاكرة بأسلوب mark-and-sweep |
| المكتبة | [stdlib.c](src/stdlib.c) و[json.c](src/json.c) و[http.c](src/http.c) | الدوال المدمجة والبيانات والشبكة |

يستخدم التشغيل المباشر المسار نفسه، مع تمرير البايتات في الذاكرة. لا يحتاج المترجم أو المشغّل إلى محرك تنفيذ خارجي أو JIT. ينتج Make أيضًا `build/libdocode.a`. تتيح [واجهة C](include/docode.h) إنشاء جلسة عبر `do_new` ثم استخدام `do_run` أو `do_execute` وتحريرها عبر `do_free`. استخدم جلسة مستقلة لكل مسار تنفيذ متزامن.

## DoCode على iOS

[تنزيل DoCode.ipa للأجهزة](https://github.com/kkkik/Donut/releases/download/ios-v0.1.0-unsigned/DoCode.ipa) · نسخة غير موقّعة تتطلب توقيع Apple قبل التثبيت.

افتح [مشروع Xcode](ios/DoCode.xcodeproj) واختر مخطط DoCode. يوفر التطبيق قائمة ملفات ومحررًا بتلوين الكلمات وزر تشغيل ووحدة تحكم. تدعم الواجهة اتجاه RTL مع إمكانية التبديل إلى الإنجليزية. يبقى اتجاه الشيفرة من اليسار إلى اليمين.

تُحفظ الملفات في Documents داخل حاوية التطبيق. يدعم المشروع الاستيراد من Files وتسجيل امتداد .do للفتح من تطبيقات أخرى والمشاركة من المحرر. راجع [البناء والتجربة والتوقيع](docs/IOS.md).

يتطلّب التشغيل على جهاز فعلي Xcode وتوقيعًا بحساب Apple Developer. تنتهي صلاحية التوقيع المجاني عادة بعد سبعة أيام. يتطلب التوزيع عبر TestFlight أو App Store عضوية مدفوعة.

## الاختبارات

```sh
make clean test
```

يشمل الاختبار مطابقة ناتج المثال بالبايت، وقراءة ملف مترجم، وتشخيص الأخطاء، والوراثة، وجمع الكائنات الدائرية، وعميل HTTP وسيرفر محلي. مع توفر Swift وplutil شغّل أيضًا `sh tests/project.sh` لفحص ملفات المشروع وربط Swift مع C. يضم [مسار التكامل المستمر](.github/workflows/ci.yml) بناءً للمحاكي على macOS.

## حدود النسخة التجريبية 0.1

- شغّل ملفات موثوقة فقط على سطح المكتب. تستطيع السكربتات تنفيذ أوامر النظام وقراءة الملفات وتعديلها بصلاحيات المستخدم. ملفات .dobc لها الصلاحيات نفسها.
- يقتصر السيرفر على الجهاز المحلي ويدعم HTTP نصيًا. لا يوجد TLS أو نقل مجزأ. راجع [الدوال والحدود](docs/LIBRARY.md).
- تُعطّل نسخة iOS وصول السكربتات إلى الملفات والشبكة والصدفة والبيئة والإدخال التفاعلي. يبقى فتح المستندات وحفظها من مسؤولية التطبيق.
- الحد الأقصى للمصدر 1 MiB، وللتعليمات 65536 تعليمة، وللتنفيذ عشرة ملايين خطوة لكل تشغيل. حد كومة القيم 64 MiB. تحتفظ الجلسة بالشيفرة التي تعرّف الدوال والحقول حتى تحريرها.
- أسماء المعرّفات ASCII. تقبل النصوص العربية بترميز UTF-8. تُحسب أعمدة الأخطاء وأطوال النصوص بالبايت. رسائل المترجم بالإنجليزية.
- تستمد الشارات بياناتها من GitHub بعد النشر. تقيس شارة التنزيلات تنزيلات مرفقات الإصدارات فقط. لا يجمع المشغّل إحصاءات استخدام.
