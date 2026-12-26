set -eu
for token in 'so:' 'def<create>' 'Test: str "Hello"' 'create ->' 'print Text(Test)' 'so do' 'Main->def:Test'; do
 grep -Fq "$token" examples/hello.do
 grep -Fq "$(echo "$token" | sed 's/</\&lt;/g;s/def\(&lt;create\)>/def\1\&gt;/')" docs/SPEC.md
done
