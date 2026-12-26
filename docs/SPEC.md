# Donut 0.1 | مواصفات اللغة

المصدر UTF-8 بامتداد `.do`. تُحسب الأعمدة ببايتات UTF-8 ابتداءً من 1. تتجاهل اللغة المسافات والأسطر والتعليقات من # إلى نهاية السطر. الأسماء حساسة لحالة الحروف. الاسم يبدأ بحرف إنجليزي أو شرطة سفلية، ثم يقبل الأرقام أيضًا.

## تفسير المثال المرجعي

| الكتابة | الدور |
|---|---|
| package Main | اسم الحزمة |
| program is Main | اسم البرنامج |
| so: | بداية جسم البرنامج |
| def&lt;create&gt; : | دالة بلا معاملات يبدأ جسمها بعد النقطتين |
| Test: str "Hello" | متغير محلي اسمه Test وتلميح نوعه str وقيمته Hello بلا علامة مساواة |
| , | فاصل بين جملتين |
| create -> | إلحاق الجملة التالية بجسم create |
| print Text(Test) | تحويل القيمة إلى نص وطباعته بلا سطر جديد |
| so do | نهاية جسم البرنامج وأمر التشغيل |
| Main->def:Test | اختيار الدالة الوحيدة التي تعرّف Test مباشرة في جسمها وتشغيلها |

**قراران للتأكيد.** نعامل so: وso do كتركيبين ثابتين. لا معنى مستقلًا لـso. الاسم Test متغير وليس دالة. اختيار نقطة الدخول يتم وقت الترجمة ويفشل إذا لم توجد دالة واحدة مطابقة بلا معاملات. لا تُستدعى قيمة المتغير. خارج هذا المثال يستخدم -> للوصول إلى عضو أو استدعاء طريقة.

## EBNF

الكلمات المحجوزة هي `package program is so def do class extends private return if else while true false None`. أسماء الأنواع والدوال المدمجة سياقية. الأقواس المربعة في النحو تعني الاختيار والمعقوفة تعني التكرار، والمحارف بين علامتي اقتباس حرفية.

```ebnf
file = program | statements ;
program = "package" id "program" "is" id "so" ":" definition { "," definition } "so" "do" id "->" "def" ":" id ;
definition = "def" "<" id ">" ":" statement { "," id "->" statement } ;
statements = [ statement { "," statement } [ "," ] ] ;
statement = binding | expression | "return" expression | function | classDecl
          | "if" expression block [ "else" block ] | "while" expression block ;
binding = id ":" [ hint ] expression | id "->" id ":" [ hint ] expression ;
function = "def" "<" id ">" "(" [ id { "," id } ] ")" ":" block ;
classDecl = "class" id [ "extends" id ] "{" [ member { "," member } [ "," ] ] "}" ;
member = [ "private" ] ( function | id ":" [ hint ] expression ) ;
block = "{" statements "}" ;
expression = comparison { ( "==" | "!=" ) comparison } ;
comparison = sum { ( "<" | ">" | "<=" | ">=" ) sum } ;
sum = product { ( "+" | "-" ) product } ;
product = unary { ( "*" | "/" | "%" ) unary } ;
unary = ( "-" | "!" ) unary | primary { "->" id [ arguments ] } ;
primary = int | float | string | "true" | "false" | "None" | id [ arguments ]
        | "(" expression ")" | "[" [ items ] "]" | "{" [ pair { "," pair } ] "}" ;
pair = expression ":" expression ;
arguments = "(" [ items ] ")" ;
items = expression { "," expression } ;
hint = "int" | "float" | "str" | "bool" | "list" | "dict" ;
```

في الصيغة المختصرة تقبل الجملة أيضًا `print expression`، ويجب أن يطابق اسم الإلحاق اسم الدالة. تتوقف الإلحاقات قبل فاصلة تليها def. في السكربت تُنفذ الجمل بترتيبها. تُعرّف الدوال والأصناف في المستوى الأعلى فقط. تسبق التعريفات استعمالها أثناء التنفيذ.

## القيم والنطاقات

- int عدد صحيح عشري بإشارة 64 بت، وfloat عشري مزدوج مثل 2.5. القسمة تعيد float. السلاسل بين علامتي اقتباس مزدوجتين وتدعم `\n \r \t \\ \"`. يجمع + نصين أو عددين.
- bool يأخذ true أو false. الشرط يتطلب bool. القيمة الفارغة None. list قائمة مرتبة وفهرستها من صفر. dict قاموس بمفاتيح نصية. الكائنات والحاويات تُمرّر بالمرجع.
- التلميح اختياري ويُفحص عند تنفيذ جملة الربط التي تحمله. إعادة الربط ممكنة بنوع مختلف. نطاق محلي لكل استدعاء مع قراءة المتغيرات العامة. لا تنشئ كتل التحكم نطاقًا. تعيد الدوال None ضمنيًا.
- ينشئ Name() كائنًا ويهيئ حقوله من الأب إلى الابن. self للمستقبِل داخل الطرق. الوراثة أحادية، ويمكن تجاوز الطرق. private يقصر الوصول على طرق الصنف المعلن. تسبق الحقول والطرق أسماء الطرق المدمجة عند التعامل مع الكائنات.
