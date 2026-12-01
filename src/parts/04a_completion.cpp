// ===========================================================================
// Autocomplete and snippets (Scintilla editors).
//
// While typing, a list offers the language's keywords, words already in the
// document and snippet names. A snippet is a named template: type its name
// and press Tab (or pick it from the list); Tab then walks through its
// placeholders. Built-in snippets can be extended or replaced in
// snippets.txt in the data folder.
// ===========================================================================

struct Snippet {
    std::wstring trigger, description, body;
    std::vector<int> languages;  // empty: every language
};

int SnippetLanguageId(std::wstring name) {
    for (wchar_t& c : name) c = static_cast<wchar_t>(towlower(c));
    static const std::unordered_map<std::wstring, int> names = {
        {L"html", kLanguageHtml}, {L"css", kLanguageCss}, {L"js", kLanguageJavaScript}, {L"javascript", kLanguageJavaScript},
        {L"ts", kLanguageTypeScript}, {L"typescript", kLanguageTypeScript}, {L"c", kLanguageCpp}, {L"cpp", kLanguageCpp}, {L"c++", kLanguageCpp},
        {L"py", kLanguagePython}, {L"python", kLanguagePython}, {L"json", kLanguageJson}, {L"md", kLanguageMarkdown}, {L"markdown", kLanguageMarkdown},
        {L"sql", kLanguageSql}, {L"ps", kLanguagePowerShell}, {L"powershell", kLanguagePowerShell}, {L"xml", kLanguageXml},
        {L"yaml", kLanguageYaml}, {L"yml", kLanguageYaml}, {L"ini", kLanguageConfig}, {L"config", kLanguageConfig},
        {L"sh", kLanguageShell}, {L"shell", kLanguageShell}, {L"bash", kLanguageShell}, {L"bat", kLanguageBatch}, {L"batch", kLanguageBatch},
        {L"java", kLanguageJava}, {L"cs", kLanguageCSharp}, {L"csharp", kLanguageCSharp}, {L"c#", kLanguageCSharp}, {L"go", kLanguageGo},
        {L"rust", kLanguageRust}, {L"rs", kLanguageRust}, {L"php", kLanguagePhp}, {L"dockerfile", kLanguageDockerfile},
    };
    const auto found = names.find(name);
    return found == names.end() ? kLanguageAuto : found->second;
}

std::wstring SnippetTrim(const std::wstring& text) {
    size_t start = 0, end = text.size();
    while (start < end && iswspace(text[start])) ++start;
    while (end > start && iswspace(text[end - 1])) --end;
    return text.substr(start, end - start);
}

// File format: a header line "=== name | languages | description", then the
// body up to the next header. Languages are comma separated, "*" for all.
std::vector<Snippet> ParseSnippets(const std::wstring& text) {
    std::vector<Snippet> snippets;
    bool open = false;
    const auto finish = [&] {
        if (!open) return;
        std::wstring& body = snippets.back().body;
        while (!body.empty() && (body.back() == L'\n' || body.back() == L' ' || body.back() == L'\t')) body.pop_back();
        if (snippets.back().trigger.empty() || body.empty()) snippets.pop_back();
        open = false;
    };
    for (size_t start = 0; start <= text.size();) {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(start, end - start);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        start = end + 1;
        if (line.rfind(L"===", 0) == 0) {
            finish();
            Snippet snippet;
            std::vector<std::wstring> parts;
            for (size_t from = 3;;) {
                const size_t bar = line.find(L'|', from);
                parts.push_back(SnippetTrim(line.substr(from, bar == std::wstring::npos ? std::wstring::npos : bar - from)));
                if (bar == std::wstring::npos) break;
                from = bar + 1;
            }
            snippet.trigger = parts[0];
            if (parts.size() > 1) {
                std::wstring name;
                for (const wchar_t c : parts[1] + L",") {
                    if (c != L',' && c != L' ') { name += c; continue; }
                    if (const int id = SnippetLanguageId(name); id != kLanguageAuto) snippet.languages.push_back(id);
                    name.clear();
                }
            }
            if (parts.size() > 2) snippet.description = parts[2];
            snippets.push_back(std::move(snippet));
            open = true;
        } else if (open) {
            snippets.back().body += line + L"\n";
        }
    }
    finish();
    return snippets;
}

const wchar_t* kBuiltinSnippets = LR"SNIP(
=== log | js,ts | console.log
console.log($1);$0
=== fn | js,ts | 函数
function ${1:name}($2) {
	$0
}
=== afn | js,ts | 箭头函数
const ${1:name} = ($2) => {
	$0
};
=== for | js,ts | for 循环
for (let ${1:i} = 0; ${1:i} < ${2:n}; ${1:i}++) {
	$0
}
=== forof | js,ts | for...of 循环
for (const ${1:item} of ${2:items}) {
	$0
}
=== if | js,ts,c,java,cs,php | if 语句
if ($1) {
	$0
}
=== ife | js,ts,c,java,cs,php | if / else
if ($1) {
	$2
} else {
	$0
}
=== try | js,ts,java,cs,php | try / catch
try {
	$1
} catch (${2:error}) {
	$0
}
=== class | js,ts | 类
class ${1:Name} {
	constructor($2) {
		$0
	}
}
=== imp | js,ts | import
import { $2 } from "${1:module}";$0
=== fetch | js,ts | fetch 请求
const ${1:response} = await fetch(${2:url});
const ${3:data} = await ${1:response}.json();$0
=== def | py | 函数
def ${1:name}($2):
	$0
=== class | py | 类
class ${1:Name}:
	def __init__(self$2):
		$0
=== for | py | for 循环
for ${1:item} in ${2:items}:
	$0
=== if | py | if 语句
if $1:
	$0
=== ife | py | if / else
if $1:
	$2
else:
	$0
=== try | py | try / except
try:
	$1
except ${2:Exception} as ${3:error}:
	$0
=== main | py | 入口
if __name__ == "__main__":
	${0:main()}
=== with | py | with open
with open(${1:path}, "${2:r}", encoding="utf-8") as ${3:file}:
	$0
=== for | c,java,cs | for 循环
for (int ${1:i} = 0; ${1:i} < ${2:n}; ++${1:i}) {
	$0
}
=== while | js,ts,c,java,cs,php | while 循环
while ($1) {
	$0
}
=== switch | js,ts,c,java,cs | switch 语句
switch (${1:value}) {
case ${2:x}:
	$0
	break;
default:
	break;
}
=== main | c | main 函数
int main(int argc, char* argv[]) {
	$0
	return 0;
}
=== inc | c | #include
#include <${1:iostream}>$0
=== class | c | 类
class ${1:Name} {
public:
	${1:Name}($2);
	$0
};
=== main | java | main 方法
public static void main(String[] args) {
	$0
}
=== sout | java | System.out.println
System.out.println($1);$0
=== cw | cs | Console.WriteLine
Console.WriteLine($1);$0
=== func | go | 函数
func ${1:name}($2) $3 {
	$0
}
=== iferr | go | if err != nil
if err != nil {
	return ${1:err}
}$0
=== for | go | for range
for ${1:i}, ${2:item} := range ${3:items} {
	$0
}
=== main | go | main 函数
func main() {
	$0
}
=== fn | rust | 函数
fn ${1:name}($2) ${3:-> ()} {
	$0
}
=== for | rust | for 循环
for ${1:item} in ${2:items} {
	$0
}
=== match | rust | match
match ${1:value} {
	${2:pattern} => $3,
	_ => $0,
}
=== fn | php | 函数
function ${1:name}($2) {
	$0
}
=== foreach | php,cs | foreach 循环
foreach (${1:$items} as ${2:$item}) {
	$0
}
=== html5 | html | HTML5 页面骨架
<!DOCTYPE html>
<html lang="${1:zh-CN}">
<head>
	<meta charset="UTF-8">
	<meta name="viewport" content="width=device-width, initial-scale=1.0">
	<title>${2:标题}</title>
</head>
<body>
	$0
</body>
</html>
=== div | html | div
<div class="$1">
	$0
</div>
=== a | html | 链接
<a href="${1:#}">$2</a>$0
=== img | html | 图片
<img src="$1" alt="$2">$0
=== link | html | 样式表
<link rel="stylesheet" href="${1:style.css}">$0
=== script | html | 脚本
<script src="$1"></script>$0
=== ul | html | 列表
<ul>
	<li>$1</li>
	<li>$0</li>
</ul>
=== table | html | 表格
<table>
	<thead>
		<tr><th>$1</th></tr>
	</thead>
	<tbody>
		<tr><td>$0</td></tr>
	</tbody>
</table>
=== flex | css | 弹性布局
display: flex;
align-items: ${1:center};
justify-content: ${2:space-between};$0
=== media | css | 媒体查询
@media (max-width: ${1:768}px) {
	$0
}
=== sel | sql | SELECT
SELECT ${1:*}
FROM ${2:table}
WHERE ${3:1 = 1};$0
=== ins | sql | INSERT
INSERT INTO ${1:table} (${2:columns})
VALUES (${3:values});$0
=== upd | sql | UPDATE
UPDATE ${1:table}
SET ${2:column} = ${3:value}
WHERE ${4:id} = $0;
=== join | sql | LEFT JOIN
LEFT JOIN ${1:table} ${2:t} ON ${2:t}.${3:id} = $0
=== ct | sql | CREATE TABLE
CREATE TABLE ${1:name} (
	id INT PRIMARY KEY,
	$0
);
=== if | sh | if 语句
if [ $1 ]; then
	$0
fi
=== for | sh | for 循环
for ${1:item} in ${2:items}; do
	$0
done
=== sb | sh | 脚本开头
#!/usr/bin/env bash
set -euo pipefail
$0
=== fn | ps | 函数
function ${1:Verb-Noun} {
	param($2)
	$0
}
=== foreach | ps | foreach 循环
foreach ($$${1:item} in $$${2:items}) {
	$0
}
=== link | md | 链接
[${1:文字}](${2:https://})$0
=== img | md | 图片
![${1:说明}](${2:路径})$0
=== code | md | 代码块
```${1:语言}
$0
```
=== table | md | 表格
| ${1:列1} | ${2:列2} |
| --- | --- |
| $0 |  |
=== todo | md | 待办
- [ ] $0
)SNIP";

const wchar_t* kSnippetFileTemplate =
    L"# MCnotepad 代码片段\n"
    L"#\n"
    L"# 每个片段以一行 \"=== 名称 | 语言 | 说明\" 开头，下面直到下一个 === 都是片段内容。\n"
    L"# 在编辑器里输入名称后按 Tab 展开，或从补全列表里选择。\n"
    L"#\n"
    L"# 语言：用逗号分隔，* 表示所有语言。可用名称：\n"
    L"#   html css js ts c java cs go rust php py sql sh bat ps json xml yaml ini md\n"
    L"# 占位符：$1 $2 ... 按 Tab 依次跳转，${1:默认值} 带默认文字，$0 是最后光标停留的位置。\n"
    L"#   同一个编号出现多次时，离开该位置后其余几处会同步成相同内容。\n"
    L"#   要输入 $ 本身请写 $$。\n"
    L"# 这里的片段与内置片段同名同语言时，以这里的为准。保存本文件后立即生效。\n"
    L"\n"
    L"=== sign | * | 签名（示例，可删除）\n"
    L"—— ${1:姓名}\n"
    L"$0\n";

fs::path SnippetFilePath() { return g_app.dataDirectory / L"snippets.txt"; }

// Built-in snippets plus the user's file, which is re-read when it changes.
const std::vector<Snippet>& AllSnippets() {
    static std::vector<Snippet> builtin = ParseSnippets(kBuiltinSnippets);
    static std::vector<Snippet> all;
    static fs::file_time_type loadedTime{};
    static bool loaded = false;
    std::error_code error;
    const fs::path path = SnippetFilePath();
    const bool exists = !g_app.dataDirectory.empty() && fs::exists(path, error);
    const fs::file_time_type time = exists ? fs::last_write_time(path, error) : fs::file_time_type{};
    if (!loaded || time != loadedTime) {
        loaded = true;
        loadedTime = time;
        all.clear();
        if (exists) {
            std::ifstream input(path, std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
            if (bytes.rfind("\xEF\xBB\xBF", 0) == 0) bytes.erase(0, 3);
            all = ParseSnippets(Utf8ToWide(bytes));
        }
        all.insert(all.end(), builtin.begin(), builtin.end());  // user snippets come first, so they win
    }
    return all;
}

bool SnippetAppliesTo(const Snippet& snippet, int language) {
    if (snippet.languages.empty()) return true;
    for (const int id : snippet.languages) {
        if (id == language) return true;
        if (id == kLanguageJavaScript && language == kLanguageTypeScript) return true;
    }
    return false;
}

const Snippet* FindSnippet(const std::vector<Snippet>& snippets, int language, const std::wstring& trigger) {
    for (const Snippet& snippet : snippets) {
        if (snippet.trigger == trigger && SnippetAppliesTo(snippet, language)) return &snippet;
    }
    return nullptr;
}

// ---- Expanding ---------------------------------------------------------------------------

struct SnippetStop { int index; Sci_Position start, end; };

// Body -> UTF-8 text with every following line indented like the first, and
// the byte ranges of its placeholders (relative to the start of the text).
std::string ExpandSnippetBody(const std::wstring& body, const std::string& indent, std::vector<SnippetStop>& stops) {
    const std::string source = WideToUtf8(body);
    std::string out;
    stops.clear();
    bool hasFinal = false;
    for (size_t i = 0; i < source.size(); ++i) {
        const char c = source[i];
        if (c == '\n') { out += '\r'; out += indent; continue; }
        if (c == '\r') continue;
        if (c != '$' || i + 1 >= source.size()) { out += c; continue; }
        const char next = source[i + 1];
        if (next == '$') { out += '$'; ++i; continue; }
        if (next >= '0' && next <= '9') {
            size_t j = i + 1;
            int index = 0;
            while (j < source.size() && source[j] >= '0' && source[j] <= '9') index = index * 10 + (source[j++] - '0');
            stops.push_back({index, static_cast<Sci_Position>(out.size()), static_cast<Sci_Position>(out.size())});
            hasFinal = hasFinal || index == 0;
            i = j - 1;
            continue;
        }
        if (next == '{') {
            size_t j = i + 2;
            int index = 0;
            const size_t digits = j;
            while (j < source.size() && source[j] >= '0' && source[j] <= '9') index = index * 10 + (source[j++] - '0');
            const size_t close = source.find('}', j);
            if (j > digits && close != std::string::npos && (source[j] == ':' || source[j] == '}')) {
                const std::string value = source[j] == ':' ? source.substr(j + 1, close - j - 1) : std::string();
                stops.push_back({index, static_cast<Sci_Position>(out.size()), static_cast<Sci_Position>(out.size() + value.size())});
                out += value;
                hasFinal = hasFinal || index == 0;
                i = close;
                continue;
            }
        }
        out += c;
    }
    if (!hasFinal) stops.push_back({0, static_cast<Sci_Position>(out.size()), static_cast<Sci_Position>(out.size())});
    return out;
}

struct SnippetSession {
    HWND editor = nullptr;
    Sci_Position begin = 0, end = 0;
    std::vector<SnippetStop> stops;
    std::vector<int> order;  // placeholder numbers in visiting order, 0 last
    size_t current = 0;
    bool internal = false;   // our own edits are not tracked as typing
};
SnippetSession g_snippet;

SnippetStop* SnippetFirstStop(SnippetSession& session, int index) {
    for (SnippetStop& stop : session.stops) if (stop.index == index) return &stop;
    return nullptr;
}

// Keeps the placeholder ranges in step with an edit (typing, deleting, undo).
void SnippetTrackChange(SnippetSession& session, bool insert, Sci_Position position, Sci_Position length) {
    const SnippetStop* active = session.current < session.order.size() ? SnippetFirstStop(session, session.order[session.current]) : nullptr;
    if (insert) {
        for (SnippetStop& stop : session.stops) {
            if (&stop == active) {
                if (position < stop.start) { stop.start += length; stop.end += length; }
                else if (position <= stop.end) stop.end += length;
            } else if (position <= stop.start) { stop.start += length; stop.end += length; }
            else if (position < stop.end) stop.end += length;
        }
        if (position < session.begin) session.begin += length;
        if (position <= session.end) session.end += length;
    } else {
        const auto pull = [&](Sci_Position& bound) {
            if (bound >= position + length) bound -= length;
            else if (bound > position) bound = position;
        };
        for (SnippetStop& stop : session.stops) { pull(stop.start); pull(stop.end); }
        pull(session.begin);
        pull(session.end);
    }
}

void SnippetEnd() { g_snippet = SnippetSession{}; }

// The other places with the same number take the text of the first one.
void SnippetSyncMirrors(SnippetSession& session) {
    if (session.current >= session.order.size()) return;
    const int index = session.order[session.current];
    SnippetStop* first = SnippetFirstStop(session, index);
    if (!first) return;
    HWND editor = session.editor;
    std::string text(static_cast<size_t>(std::max<Sci_Position>(0, first->end - first->start)), '\0');
    Sci(editor, SCI_SETTARGETRANGE, first->start, first->end);
    if (!text.empty()) Sci(editor, SCI_GETTARGETTEXT, 0, reinterpret_cast<sptr_t>(text.data()));
    session.internal = true;
    for (SnippetStop& stop : session.stops) {
        if (stop.index != index || &stop == first) continue;
        const Sci_Position oldEnd = stop.end, delta = static_cast<Sci_Position>(text.size()) - (stop.end - stop.start);
        Sci(editor, SCI_SETTARGETRANGE, stop.start, stop.end);
        Sci(editor, SCI_REPLACETARGET, text.size(), reinterpret_cast<sptr_t>(text.data()));
        stop.end = stop.start + static_cast<Sci_Position>(text.size());
        for (SnippetStop& other : session.stops) {
            if (&other == &stop) continue;
            if (other.start >= oldEnd) other.start += delta;
            if (other.end >= oldEnd) other.end += delta;
        }
        if (session.end >= oldEnd) session.end += delta;
    }
    session.internal = false;
}

void SnippetSelectCurrent() {
    SnippetSession& session = g_snippet;
    if (session.current >= session.order.size()) { SnippetEnd(); return; }
    const int index = session.order[session.current];
    const SnippetStop* stop = SnippetFirstStop(session, index);
    if (!stop) { SnippetEnd(); return; }
    session.internal = true;
    Sci(session.editor, SCI_SETSEL, stop->start, stop->end);
    Sci(session.editor, SCI_SCROLLCARET);
    session.internal = false;
    if (index == 0) SnippetEnd();  // the last stop: back to normal typing
}

void SnippetAdvance(int direction) {
    SnippetSession& session = g_snippet;
    Sci(session.editor, SCI_BEGINUNDOACTION);
    SnippetSyncMirrors(session);
    Sci(session.editor, SCI_ENDUNDOACTION);
    if (direction < 0) { if (session.current > 0) --session.current; }
    else ++session.current;
    SnippetSelectCurrent();
}

// Replaces [from, to) with the snippet and selects its first placeholder.
void InsertSnippet(HWND editor, const Snippet& snippet, Sci_Position from, Sci_Position to) {
    SnippetEnd();
    // Indent of the line the snippet starts on.
    const Sci_Position line = Sci(editor, SCI_LINEFROMPOSITION, from);
    const Sci_Position lineStart = Sci(editor, SCI_POSITIONFROMLINE, line);
    std::string indent;
    for (Sci_Position at = lineStart; at < from; ++at) {
        const char c = static_cast<char>(Sci(editor, SCI_GETCHARAT, at));
        if (c != ' ' && c != '\t') break;
        indent += c;
    }
    SnippetSession session;
    session.editor = editor;
    const std::string text = ExpandSnippetBody(snippet.body, indent, session.stops);
    for (SnippetStop& stop : session.stops) { stop.start += from; stop.end += from; }
    session.begin = from;
    session.end = from + static_cast<Sci_Position>(text.size());
    std::set<int> numbers;
    for (const SnippetStop& stop : session.stops) if (stop.index != 0) numbers.insert(stop.index);
    session.order.assign(numbers.begin(), numbers.end());
    session.order.push_back(0);
    session.internal = true;
    g_snippet = session;
    Sci(editor, SCI_BEGINUNDOACTION);
    Sci(editor, SCI_SETTARGETRANGE, from, to);
    Sci(editor, SCI_REPLACETARGET, text.size(), reinterpret_cast<sptr_t>(text.data()));
    Sci(editor, SCI_ENDUNDOACTION);
    g_snippet.internal = false;
    SnippetSelectCurrent();
}

// ---- The completion list -----------------------------------------------------------------

constexpr const char* kSnippetMark = "  \xC2\xBB ";  // "  » " between a snippet's name and its description

bool CompletionWordByte(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

bool CompletionPrefixMatch(const char* word, size_t length, const std::string& prefix) {
    if (length < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (tolower(static_cast<unsigned char>(word[i])) != tolower(static_cast<unsigned char>(prefix[i]))) return false;
    }
    return true;
}

// Words in a stretch of text that start with the prefix; the word at
// `skipOffset` (the one being typed) is left out.
void CollectDocumentWords(const char* data, size_t size, const std::string& prefix, size_t skipOffset, std::set<std::string>& words, size_t limit = 300) {
    for (size_t i = 0; i < size && words.size() < limit;) {
        if (!CompletionWordByte(static_cast<unsigned char>(data[i]))) { ++i; continue; }
        size_t end = i;
        while (end < size && CompletionWordByte(static_cast<unsigned char>(data[end]))) ++end;
        const size_t length = end - i;
        const bool digitStart = data[i] >= '0' && data[i] <= '9';
        if (!digitStart && i != skipOffset && length >= 3 && length > prefix.size() && length <= 64 && CompletionPrefixMatch(data + i, length, prefix)) {
            words.emplace(data + i, length);
        }
        i = end;
    }
}

const std::vector<std::string>& ExtraLanguageWords(int language) {
    static const auto split = [](const char* words) {
        std::vector<std::string> list;
        std::istringstream stream(words);
        for (std::string word; stream >> word;) list.push_back(word);
        return list;
    };
    static const std::vector<std::string> html = split(
        "html head body title meta link script style div span header footer main section article aside nav h1 h2 h3 h4 h5 h6 "
        "paragraph img picture source video audio canvas svg iframe table thead tbody tfoot tr th td caption colgroup form input "
        "button select option optgroup textarea label fieldset legend datalist output progress details summary dialog template "
        "blockquote pre code strong small figure figcaption class href src alt width height type name value placeholder "
        "required disabled readonly checked selected target rel charset content viewport onclick onchange onsubmit "
        "autocomplete autofocus maxlength minlength pattern action method enctype colspan rowspan hidden tabindex");
    static const std::vector<std::string> css = split(
        "display position top right bottom left width height margin padding border background color font overflow opacity "
        "transform transition animation cursor content visibility float clear flex grid gap order outline filter "
        "min-width max-width min-height max-height margin-top margin-right margin-bottom margin-left padding-top padding-right "
        "padding-bottom padding-left border-radius border-color border-width border-style border-top border-bottom border-left "
        "border-right background-color background-image background-size background-position background-repeat font-size "
        "font-weight font-family font-style line-height letter-spacing text-align text-decoration text-transform text-overflow "
        "text-shadow white-space word-break overflow-x overflow-y box-shadow box-sizing z-index flex-direction flex-wrap "
        "flex-grow flex-shrink flex-basis justify-content align-items align-self align-content grid-template-columns "
        "grid-template-rows grid-column grid-row pointer-events user-select object-fit vertical-align list-style "
        "absolute relative fixed sticky block inline inline-block none hidden visible auto center space-between space-around "
        "column nowrap pointer solid dashed transparent inherit initial important ellipsis uppercase lowercase bold normal italic");
    static const std::vector<std::string> none;
    return language == kLanguageHtml || language == kLanguageXml ? html : language == kLanguageCss ? css : none;
}

// Everything that can complete `prefix`: snippets, the language's words and
// words from the text around the caret.
std::vector<std::string> CompletionCandidates(int language, const std::string& prefix, const char* text, size_t textSize, size_t skipOffset,
    const std::vector<Snippet>& snippets) {
    std::set<std::string> words;
    const bool upper = !prefix.empty() && prefix[0] >= 'A' && prefix[0] <= 'Z';
    const auto addWord = [&](std::string word, bool caseInsensitive) {
        if (word.size() <= prefix.size() || !CompletionPrefixMatch(word.data(), word.size(), prefix)) return;
        if (caseInsensitive && upper) for (char& c : word) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
        words.insert(std::move(word));
    };
    if (const CodeSpec* spec = SpecFor(language)) {
        for (const auto* set : {&spec->keywords, &spec->types, &spec->constants, &spec->builtins}) {
            for (const std::wstring& word : *set) addWord(WideToUtf8(word), spec->caseInsensitive);
        }
    }
    for (const std::string& word : ExtraLanguageWords(language)) addWord(word, false);
    if (text) CollectDocumentWords(text, textSize, prefix, skipOffset, words);
    // With an all-capitals word and its lower-case twin both present (SQL), keep one.
    std::vector<std::string> list;
    std::unordered_set<std::string> triggers;
    for (const Snippet& snippet : snippets) {
        if (!SnippetAppliesTo(snippet, language)) continue;
        const std::string trigger = WideToUtf8(snippet.trigger);
        if (trigger.size() < prefix.size() || !CompletionPrefixMatch(trigger.data(), trigger.size(), prefix)) continue;
        if (!triggers.insert(trigger).second) continue;  // an earlier (user) snippet has this name
        list.push_back(trigger + kSnippetMark + WideToUtf8(snippet.description.empty() ? L"片段" : snippet.description));
    }
    list.insert(list.end(), words.begin(), words.end());
    return list;
}

int LanguageOfEditor(HWND editor) {
    for (const TabDocument& document : g_app.documents) if (document.editor == editor) return EffectiveLanguage(document);
    // The split view's second view shows the active tab's document.
    if (const TabDocument* active = ActiveDocument()) return EffectiveLanguage(*active);
    return kLanguagePlain;
}

bool EditorHasMultiCaret(HWND editor) {
    for (const TabDocument& document : g_app.documents) if (document.editor == editor) return !document.multiCarets.empty();
    return false;
}

// Start of the word that ends at `position`.
Sci_Position CompletionWordStart(HWND editor, Sci_Position position) {
    Sci_Position start = position;
    while (start > 0 && position - start < 64 && CompletionWordByte(static_cast<unsigned char>(Sci(editor, SCI_GETCHARAT, start - 1)))) --start;
    return start;
}

void ShowCompletion(HWND editor, bool manual) {
    if (!IsScintillaEditor(editor) || EditorHasMultiCaret(editor)) return;
    if (Sci(editor, SCI_GETSELECTIONEMPTY) == 0 || Sci(editor, SCI_GETREADONLY) != 0) return;
    const Sci_Position position = Sci(editor, SCI_GETCURRENTPOS);
    const Sci_Position start = CompletionWordStart(editor, position);
    std::string prefix;
    for (Sci_Position at = start; at < position; ++at) prefix += static_cast<char>(Sci(editor, SCI_GETCHARAT, at));
    if (!manual && (prefix.size() < 2 || (prefix[0] >= '0' && prefix[0] <= '9'))) return;
    // Words come from up to 256 KB on each side of the caret, so a huge file costs nothing more.
    const Sci_Position length = Sci(editor, SCI_GETLENGTH);
    const Sci_Position from = std::max<Sci_Position>(0, start - 256 * 1024), to = std::min(length, position + 256 * 1024);
    const char* text = reinterpret_cast<const char*>(Sci(editor, SCI_GETRANGEPOINTER, from, to - from));
    const std::vector<std::string> list = CompletionCandidates(LanguageOfEditor(editor), prefix, text, static_cast<size_t>(to - from),
        static_cast<size_t>(start - from), AllSnippets());
    if (list.empty()) {
        if (manual) ShowNotice(L"没有可补全的内容");
        return;
    }
    std::string joined;
    for (const std::string& item : list) { if (!joined.empty()) joined += '\n'; joined += item; }
    Sci(editor, SCI_AUTOCSETSEPARATOR, '\n');
    Sci(editor, SCI_AUTOCSETTYPESEPARATOR, 0x1E);
    Sci(editor, SCI_AUTOCSETIGNORECASE, 1);
    Sci(editor, SCI_AUTOCSETCASEINSENSITIVEBEHAVIOUR, SC_CASEINSENSITIVEBEHAVIOUR_RESPECTCASE);
    Sci(editor, SCI_AUTOCSETORDER, SC_ORDER_PERFORMSORT);
    Sci(editor, SCI_AUTOCSETMAXHEIGHT, 10);
    Sci(editor, SCI_AUTOCSETMAXWIDTH, 60);
    Sci(editor, SCI_AUTOCSETAUTOHIDE, 1);
    Sci(editor, SCI_AUTOCSETCHOOSESINGLE, 0);
    Sci(editor, SCI_AUTOCSETDROPRESTOFWORD, 0);
    Sci(editor, SCI_AUTOCSHOW, prefix.size(), reinterpret_cast<sptr_t>(joined.c_str()));
}

// SCN_CHARADDED
void CompletionCharAdded(HWND editor, int character) {
    if (!g_app.autoComplete || character > 0x7F || !CompletionWordByte(static_cast<unsigned char>(character))) return;
    if (Sci(editor, SCI_AUTOCACTIVE) != 0) return;  // the open list narrows by itself
    if (g_imeComposingEditors.find(editor) != g_imeComposingEditors.end()) return;
    ShowCompletion(editor, false);
}

// SCN_AUTOCSELECTION: a snippet entry expands instead of being inserted as text.
void CompletionSelected(HWND editor, const char* text, Sci_Position wordStart) {
    if (!text) return;
    const std::string item = text;
    const size_t mark = item.find(kSnippetMark);
    if (mark == std::string::npos) return;
    Sci(editor, SCI_AUTOCCANCEL);
    const Snippet* snippet = FindSnippet(AllSnippets(), LanguageOfEditor(editor), Utf8ToWide(item.substr(0, mark)));
    if (snippet) InsertSnippet(editor, *snippet, wordStart, Sci(editor, SCI_GETCURRENTPOS));
}

void CompletionModified(HWND editor, int type, Sci_Position position, Sci_Position length) {
    if (g_snippet.editor != editor || g_snippet.internal) return;
    if (type & SC_MOD_INSERTTEXT) SnippetTrackChange(g_snippet, true, position, length);
    else if (type & SC_MOD_DELETETEXT) SnippetTrackChange(g_snippet, false, position, length);
}

// The caret leaving the snippet ends the placeholder walk.
void CompletionSelectionChanged(HWND editor) {
    if (g_snippet.editor != editor || g_snippet.internal) return;
    const Sci_Position caret = Sci(editor, SCI_GETCURRENTPOS);
    if (caret < g_snippet.begin || caret > g_snippet.end) SnippetEnd();
}

void CompletionEditorClosed(HWND editor) {
    if (g_snippet.editor == editor) SnippetEnd();
}

// Keys of the list and of snippets. 0: not ours, 1: handled, 2: give the key
// straight to Scintilla (its list is open).
int CompletionHandleKey(HWND editor, UINT message, WPARAM wParam) {
    static bool swallowTab = false;
    if (!IsScintillaEditor(editor)) return 0;
    if (message == WM_CHAR) {
        if (wParam == L'\t' && swallowTab) { swallowTab = false; return 1; }
        return 0;
    }
    if (message != WM_KEYDOWN) return 0;
    swallowTab = false;
    const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0, alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    // Tab right after a snippet's full name expands it, even with the list open.
    if (wParam == VK_TAB && !control && !alt && !shift && g_snippet.editor != editor && g_app.autoComplete &&
        !EditorHasMultiCaret(editor) && Sci(editor, SCI_GETSELECTIONEMPTY) != 0) {
        const Sci_Position position = Sci(editor, SCI_GETCURRENTPOS);
        const Sci_Position start = CompletionWordStart(editor, position);
        std::string word;
        for (Sci_Position at = start; at < position; ++at) word += static_cast<char>(Sci(editor, SCI_GETCHARAT, at));
        if (const Snippet* snippet = word.empty() ? nullptr : FindSnippet(AllSnippets(), LanguageOfEditor(editor), Utf8ToWide(word))) {
            Sci(editor, SCI_AUTOCCANCEL);
            InsertSnippet(editor, *snippet, start, position);
            swallowTab = true;
            return 1;
        }
    }
    if (Sci(editor, SCI_AUTOCACTIVE) != 0) {
        switch (wParam) {
        case VK_RETURN: case VK_TAB: case VK_ESCAPE: case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT:
            return 2;
        default:
            return 0;
        }
    }
    if (wParam == VK_ESCAPE && g_snippet.editor == editor) { SnippetEnd(); return 0; }
    if (wParam != VK_TAB || control || alt || g_snippet.editor != editor) return 0;
    SnippetAdvance(shift ? -1 : 1);
    swallowTab = true;
    return 1;
}

void ApplyCompletionColors(HWND editor) {
    const ThemePalette& palette = CurrentPalette();
    const auto opaque = [](COLORREF color) { return static_cast<sptr_t>(color | 0xFF000000u); };
    Sci(editor, SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST, opaque(palette.controlText));
    Sci(editor, SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK, opaque(palette.controlBackground));
    Sci(editor, SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED, opaque(palette.controlText));
    Sci(editor, SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED_BACK, opaque(palette.accentSoft));
}

// 设置 → 编辑代码片段: opens snippets.txt, creating it with an explanation first.
void OpenSnippetFile() {
    const fs::path path = SnippetFilePath();
    std::error_code error;
    if (!fs::exists(path, error)) {
        std::ofstream output(path, std::ios::binary);
        output << WideToUtf8(kSnippetFileTemplate);
    }
    if (!OpenFileInNewTab(path)) ShowNotice(L"无法打开代码片段文件");
}
