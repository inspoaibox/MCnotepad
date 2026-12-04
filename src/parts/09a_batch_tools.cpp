// ===========================================================================
// Batch tools (批量处理 menu): sorting, removing duplicates, inserting lines
// or text, numbering lines, and renaming files.
//
// The first four share one dialog: a way of working, a few fields, a scope
// (selection / tab / every open tab), a live preview of before and after,
// and one undo step per tab when applied.
// ===========================================================================

std::wstring BatchLower(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(towlower(c));
    return text;
}

// Fields one way of working uses; an empty label leaves the field disabled.
struct BatchFieldSetup {
    std::wstring a, b, c;            // three text fields
    std::wstring aCue, bCue, cCue;
    std::wstring x, y, z;            // three check boxes
};

struct BatchValues {
    int mode = 0;
    std::wstring a, b, c;
    bool x = false, y = false, z = false;
    PrefixSuffixScope scope = PrefixSuffixScope::CurrentDocument;
};

struct BatchToolSpec {
    const wchar_t* title;
    std::vector<std::wstring> modes;
    BatchValues defaults;
    std::function<BatchFieldSetup(int mode)> fields;
    // Text in, text out; `summary` describes what happens, `error` stops it.
    std::function<std::wstring(const std::wstring& text, const BatchValues& values, std::wstring& summary, std::wstring& error)> transform;
};

// "\n" and "\t" typed in a field mean a line break and a tab.
std::wstring BatchUnescape(const std::wstring& text) {
    std::wstring out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == L'\\' && i + 1 < text.size()) {
            const wchar_t e = text[i + 1];
            if (e == L'n') { out += L'\r'; ++i; continue; }
            if (e == L't') { out += L'\t'; ++i; continue; }
            if (e == L'\\') { out += L'\\'; ++i; continue; }
        }
        out += text[i];
    }
    return out;
}

int BatchInt(const std::wstring& text, int fallback) {
    const std::wstring trimmed = TrimCopy(text);
    if (trimmed.empty()) return fallback;
    wchar_t* end = nullptr;
    const long value = wcstol(trimmed.c_str(), &end, 10);
    return end == trimmed.c_str() ? fallback : static_cast<int>(value);
}

// ---- Number formats for {n} --------------------------------------------------------------

std::wstring ChineseCount(int value) {
    static const wchar_t* digits = L"零一二三四五六七八九";
    if (value <= 0) return std::wstring(1, digits[0]);
    std::wstring out;
    const int thousands = value / 1000 % 10, hundreds = value / 100 % 10, tens = value / 10 % 10, ones = value % 10;
    if (value >= 10000) return std::to_wstring(value);
    bool zero = false;
    if (thousands) { out += digits[thousands]; out += L'千'; }
    if (hundreds) { out += digits[hundreds]; out += L'百'; } else if (thousands && (tens || ones)) zero = true;
    if (tens) { if (zero) { out += L'零'; zero = false; } if (!(tens == 1 && out.empty())) out += digits[tens]; out += L'十'; }
    else if ((thousands || hundreds) && ones) zero = true;
    if (ones) { if (zero) out += L'零'; out += digits[ones]; }
    return out;
}

std::wstring RomanNumber(int value, bool upper) {
    if (value <= 0 || value >= 4000) return std::to_wstring(value);
    static const std::pair<int, const wchar_t*> parts[] = {{1000, L"M"}, {900, L"CM"}, {500, L"D"}, {400, L"CD"}, {100, L"C"}, {90, L"XC"},
        {50, L"L"}, {40, L"XL"}, {10, L"X"}, {9, L"IX"}, {5, L"V"}, {4, L"IV"}, {1, L"I"}};
    std::wstring out;
    for (const auto& [n, text] : parts) while (value >= n) { out += text; value -= n; }
    return upper ? out : BatchLower(out);
}

std::wstring LetterNumber(int value, bool upper) {
    if (value <= 0) return std::to_wstring(value);
    std::wstring out;
    for (int v = value; v > 0; v = (v - 1) / 26) out.insert(out.begin(), static_cast<wchar_t>((upper ? L'A' : L'a') + (v - 1) % 26));
    return out;
}

// Fills {n} {n:3} {cn} {a} {A} {i} {I} {circle} {line} in a template.
std::wstring FillNumberTemplate(const std::wstring& pattern, int number, const std::wstring& line = L"") {
    std::wstring out;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] != L'{') { out += pattern[i]; continue; }
        const size_t close = pattern.find(L'}', i);
        if (close == std::wstring::npos) { out += pattern.substr(i); break; }
        const std::wstring key = pattern.substr(i + 1, close - i - 1);
        std::wstring value;
        if (key == L"n") value = std::to_wstring(number);
        else if (key.rfind(L"n:", 0) == 0) {
            value = std::to_wstring(std::abs(number));
            const int width = _wtoi(key.c_str() + 2);
            while (static_cast<int>(value.size()) < width) value.insert(value.begin(), L'0');
            if (number < 0) value.insert(value.begin(), L'-');
        }
        else if (key == L"cn") value = ChineseCount(number);
        else if (key == L"a") value = LetterNumber(number, false);
        else if (key == L"A") value = LetterNumber(number, true);
        else if (key == L"i") value = RomanNumber(number, false);
        else if (key == L"I") value = RomanNumber(number, true);
        else if (key == L"circle") value = number >= 1 && number <= 20 ? std::wstring(1, static_cast<wchar_t>(0x2460 + number - 1)) : L"(" + std::to_wstring(number) + L")";
        else if (key == L"line") value = line;
        else { out += pattern.substr(i, close - i + 1); i = close; continue; }
        out += value;
        i = close;
    }
    return out;
}

// ---- Sorting -----------------------------------------------------------------------------

enum SortMode { kSortText, kSortNumber, kSortNatural, kSortLength, kSortColumn, kSortShuffle, kSortReverse, kSortModeCount };

// First number in a line ("价格 12.5 元" -> 12.5); lines without one sort last.
bool LeadingNumber(const std::wstring& line, double& value) {
    for (size_t i = 0; i < line.size(); ++i) {
        if (iswdigit(line[i]) || ((line[i] == L'-' || line[i] == L'.') && i + 1 < line.size() && iswdigit(line[i + 1]))) {
            std::wstring digits;
            for (size_t j = i; j < line.size() && (iswdigit(line[j]) || line[j] == L'.' || line[j] == L',' || (j == i && line[j] == L'-')); ++j) {
                if (line[j] != L',') digits += line[j];
            }
            value = _wtof(digits.c_str());
            return true;
        }
    }
    return false;
}

std::wstring ColumnOf(const std::wstring& line, int column, const std::wstring& separator) {
    std::vector<std::wstring> cells;
    if (separator.empty()) {  // auto: tab, else comma, else runs of spaces
        const wchar_t delimiter = line.find(L'\t') != std::wstring::npos ? L'\t' : line.find(L',') != std::wstring::npos ? L',' : L' ';
        std::wstring cell;
        for (const wchar_t c : line) {
            if (c == delimiter) { if (delimiter != L' ' || !cell.empty()) cells.push_back(cell); cell.clear(); }
            else cell += c;
        }
        cells.push_back(cell);
    } else {
        for (size_t start = 0;;) {
            const size_t at = line.find(separator, start);
            cells.push_back(line.substr(start, at == std::wstring::npos ? std::wstring::npos : at - start));
            if (at == std::wstring::npos) break;
            start = at + separator.size();
        }
    }
    return column >= 1 && column <= static_cast<int>(cells.size()) ? TrimCopy(cells[static_cast<size_t>(column - 1)]) : std::wstring();
}

// Locale order (Chinese by pinyin under a Chinese locale).
int LocaleCompare(const std::wstring& a, const std::wstring& b, bool ignoreCase) {
    const int result = CompareStringEx(LOCALE_NAME_USER_DEFAULT, ignoreCase ? NORM_IGNORECASE : 0, a.c_str(), static_cast<int>(a.size()),
        b.c_str(), static_cast<int>(b.size()), nullptr, nullptr, 0);
    return result == 0 ? a.compare(b) : result - 2;
}

std::wstring SortTransform(const std::wstring& text, const BatchValues& v, std::wstring& summary, std::wstring& error) {
    std::vector<std::wstring> lines = SplitLines(text);
    const bool descending = v.x, ignoreCase = v.y, dropBlank = v.z;
    std::vector<std::wstring> blanks;
    if (dropBlank) {
        const size_t before = lines.size();
        lines.erase(std::remove_if(lines.begin(), lines.end(), [](const std::wstring& l) { return TrimCopy(l).empty(); }), lines.end());
        summary = L"去掉 " + std::to_wstring(before - lines.size()) + L" 个空行，";
    }
    const int column = BatchInt(v.a, 1);
    if (v.mode == kSortColumn && column < 1) { error = L"列号从 1 开始"; return {}; }
    switch (v.mode) {
    case kSortShuffle: {
        std::random_device seed;
        std::mt19937 random(seed());
        std::shuffle(lines.begin(), lines.end(), random);
        summary += L"已随机打乱 " + std::to_wstring(lines.size()) + L" 行（每次预览都不同）";
        return JoinLines(lines, L"\r");
    }
    case kSortReverse:
        std::reverse(lines.begin(), lines.end());
        summary += L"已反转 " + std::to_wstring(lines.size()) + L" 行";
        return JoinLines(lines, L"\r");
    default:
        break;
    }
    const auto less = [&](const std::wstring& left, const std::wstring& right) {
        int order = 0;
        switch (v.mode) {
        case kSortNumber: {
            double a = 0, b = 0;
            const bool hasA = LeadingNumber(left, a), hasB = LeadingNumber(right, b);
            if (hasA != hasB) return hasA;  // lines without a number last, either direction
            order = a < b ? -1 : a > b ? 1 : 0;
            break;
        }
        case kSortNatural: order = StrCmpLogicalW(left.c_str(), right.c_str()); break;
        case kSortLength: order = static_cast<int>(left.size()) - static_cast<int>(right.size()); break;
        case kSortColumn: {
            const std::wstring a = ColumnOf(left, column, BatchUnescape(v.b)), b = ColumnOf(right, column, BatchUnescape(v.b));
            double na = 0, nb = 0;
            const bool numeric = !a.empty() && !b.empty() && LeadingNumber(a, na) && LeadingNumber(b, nb) &&
                iswdigit(a.back()) && iswdigit(b.back());
            order = numeric ? (na < nb ? -1 : na > nb ? 1 : 0) : StrCmpLogicalW(a.c_str(), b.c_str());
            break;
        }
        default: order = LocaleCompare(left, right, ignoreCase); break;
        }
        return descending ? order > 0 : order < 0;
    };
    std::stable_sort(lines.begin(), lines.end(), less);
    summary += L"已排序 " + std::to_wstring(lines.size()) + L" 行" + (v.mode == kSortText ? L"（中文按拼音）" : L"");
    return JoinLines(lines, L"\r");
}

// ---- Duplicates --------------------------------------------------------------------------

enum DedupeMode { kDedupeKeepFirst, kDedupeKeepLast, kDedupeOnlyRepeated, kDedupeOnlyUnique, kDedupeCount, kDedupeModeCount };

std::wstring DedupeTransform(const std::wstring& text, const BatchValues& v, std::wstring& summary, std::wstring& error) {
    (void)error;
    const std::vector<std::wstring> lines = SplitLines(text);
    const bool ignoreCase = v.x, ignoreSpace = v.y, keepBlank = v.z;
    const auto key = [&](const std::wstring& line) {
        std::wstring k = ignoreSpace ? TrimCopy(line) : line;
        return ignoreCase ? BatchLower(k) : k;
    };
    std::unordered_map<std::wstring, int> counts;
    std::unordered_map<std::wstring, size_t> lastIndex;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (keepBlank && TrimCopy(lines[i]).empty()) continue;
        const std::wstring k = key(lines[i]);
        ++counts[k];
        lastIndex[k] = i;
    }
    std::vector<std::wstring> out;
    std::unordered_set<std::wstring> emitted;
    if (v.mode == kDedupeCount) {
        std::vector<std::pair<std::wstring, int>> order;
        for (const std::wstring& line : lines) {
            if (keepBlank && TrimCopy(line).empty()) continue;
            const std::wstring k = key(line);
            if (emitted.insert(k).second) order.emplace_back(ignoreSpace ? TrimCopy(line) : line, counts[k]);
        }
        std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        for (const auto& [line, count] : order) out.push_back(std::to_wstring(count) + L"\t" + line);
        summary = L"共 " + std::to_wstring(order.size()) + L" 种不同的行，按出现次数从多到少（次数和内容之间是 Tab，可直接粘贴到表格）";
        return JoinLines(out, L"\r");
    }
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::wstring& line = lines[i];
        if (keepBlank && TrimCopy(line).empty()) { out.push_back(line); continue; }
        const std::wstring k = key(line);
        const int count = counts[k];
        bool keep = false;
        switch (v.mode) {
        case kDedupeKeepFirst: keep = emitted.insert(k).second; break;
        case kDedupeKeepLast: keep = lastIndex[k] == i; break;
        case kDedupeOnlyRepeated: keep = count > 1 && emitted.insert(k).second; break;
        case kDedupeOnlyUnique: keep = count == 1; break;
        default: keep = true; break;
        }
        if (keep) out.push_back(line);
    }
    summary = L"共 " + std::to_wstring(lines.size()) + L" 行，保留 " + std::to_wstring(out.size()) + L" 行，删除 " + std::to_wstring(lines.size() - out.size()) + L" 行";
    return JoinLines(out, L"\r");
}

// ---- Inserting ---------------------------------------------------------------------------

enum InsertMode { kInsertBeforeLine, kInsertAfterLine, kInsertEveryN, kInsertAfterEach, kInsertAtColumn, kInsertTop, kInsertBottom, kInsertModeCount };

std::wstring InsertTransform(const std::wstring& text, const BatchValues& v, std::wstring& summary, std::wstring& error) {
    std::vector<std::wstring> lines = SplitLines(text);
    const std::wstring content = BatchUnescape(v.b);
    if (content.empty() && v.mode != kInsertAfterEach && v.mode != kInsertEveryN && v.mode != kInsertBeforeLine && v.mode != kInsertAfterLine) {
        error = L"填写要插入的内容";
        return {};
    }
    const int n = BatchInt(v.a, 1);
    const bool skipBlank = v.x;
    int counter = std::max(1, BatchInt(v.c, 1));
    int inserted = 0;
    const auto next = [&](const std::wstring& line = L"") { ++inserted; return FillNumberTemplate(content, counter++, line); };
    std::vector<std::wstring> out;
    switch (v.mode) {
    case kInsertBeforeLine:
    case kInsertAfterLine: {
        if (n < 1 || n > static_cast<int>(lines.size())) { error = L"N 应在 1 到 " + std::to_wstring(lines.size()) + L" 之间"; return {}; }
        const size_t at = static_cast<size_t>(v.mode == kInsertBeforeLine ? n - 1 : n);
        lines.insert(lines.begin() + static_cast<long long>(at), next());
        summary = std::wstring(L"在第 ") + std::to_wstring(n) + (v.mode == kInsertBeforeLine ? L" 行之前" : L" 行之后") + L"插入";
        return JoinLines(lines, L"\r");
    }
    case kInsertEveryN: {
        if (n < 1) { error = L"N 至少为 1"; return {}; }
        int counted = 0;
        for (size_t i = 0; i < lines.size(); ++i) {
            out.push_back(lines[i]);
            if (skipBlank && TrimCopy(lines[i]).empty()) continue;
            if (++counted % n == 0 && i + 1 < lines.size()) out.push_back(next());
        }
        break;
    }
    case kInsertAfterEach:
        for (size_t i = 0; i < lines.size(); ++i) {
            out.push_back(lines[i]);
            if (skipBlank && TrimCopy(lines[i]).empty()) continue;
            if (i + 1 < lines.size()) out.push_back(next(lines[i]));
        }
        break;
    case kInsertAtColumn:
        if (n < 0) { error = L"位置不能为负数"; return {}; }
        for (std::wstring line : lines) {
            if (!(skipBlank && TrimCopy(line).empty())) line.insert(std::min(line.size(), static_cast<size_t>(n)), next(line));
            out.push_back(std::move(line));
        }
        break;
    case kInsertTop:
        out.push_back(next());
        out.insert(out.end(), lines.begin(), lines.end());
        break;
    case kInsertBottom:
        out = lines;
        out.push_back(next());
        break;
    default:
        break;
    }
    summary = L"插入 " + std::to_wstring(inserted) + L" 处";
    return JoinLines(out, L"\r");
}

// ---- Numbering ---------------------------------------------------------------------------

enum NumberMode { kNumberAdd, kNumberRenumber, kNumberRemove, kNumberModeCount };

// An existing number at the start of a line: "1. ", "2、", "(3) ", "（4）", "①", "第5条 ", "a) ", "IV. "...
size_t ExistingNumberLength(const std::wstring& line, size_t start) {
    static const std::wregex pattern(
        LR"(^(?:\d+(?:\.\d+)*[\.、\)）:：]?\s+|\d+[\.、\)）:：]|[\(（]\d+[\)）]\s*|[①-⑳⑴-⒇⒈-⒛]\s*|第[0-9一二三四五六七八九十百千]+[条章节项步部篇]\s*|[一二三四五六七八九十]+[、\.]\s*|[a-zA-Z][\.\)]\s+|[IVXivx]+[\.\)]\s+))");
    std::wsmatch match;
    const std::wstring rest = line.substr(start);
    return std::regex_search(rest, match, pattern) ? static_cast<size_t>(match.length()) : 0;
}

std::wstring NumberTransform(const std::wstring& text, const BatchValues& v, std::wstring& summary, std::wstring& error) {
    std::vector<std::wstring> lines = SplitLines(text);
    const bool skipBlank = v.x, atEnd = v.y;
    const std::wstring pattern = v.a.empty() ? L"{n}. " : BatchUnescape(v.a);
    const int start = BatchInt(v.b, 1), step = BatchInt(v.c, 1);
    if (v.mode != kNumberRemove && pattern.find(L'{') == std::wstring::npos) { error = L"格式里要有 {n} 等序号占位符"; return {}; }
    int number = start, changed = 0;
    for (std::wstring& line : lines) {
        if (TrimCopy(line).empty() && (skipBlank || v.mode == kNumberRemove)) continue;
        size_t indent = 0;
        while (indent < line.size() && (line[indent] == L' ' || line[indent] == L'\t' || line[indent] == 0x3000)) ++indent;
        if (v.mode == kNumberRemove || v.mode == kNumberRenumber) {
            const size_t length = ExistingNumberLength(line, indent);
            if (length) { line.erase(indent, length); if (v.mode == kNumberRemove) ++changed; }
        }
        if (v.mode != kNumberRemove) {
            const std::wstring label = FillNumberTemplate(pattern, number, line);
            if (atEnd) line += label;
            else line.insert(indent, label);
            number += step;
            ++changed;
        }
    }
    summary = v.mode == kNumberRemove ? L"删除了 " + std::to_wstring(changed) + L" 行的序号" : L"编号 " + std::to_wstring(changed) + L" 行（" +
        FillNumberTemplate(pattern, start) + L"… 起）";
    return JoinLines(lines, L"\r");
}

const std::vector<BatchToolSpec>& BatchToolSpecs() {
    static const std::vector<BatchToolSpec> specs = [] {
        std::vector<BatchToolSpec> list;
        {
            BatchToolSpec sort;
            sort.title = L"排序";
            sort.modes = {L"按文本（中文按拼音）", L"按数字（取行中第一个数字）", L"自然排序（第2项在第10项之前）", L"按长度", L"按指定列", L"随机打乱", L"反转行顺序"};
            sort.defaults.a = L"1";
            sort.fields = [](int mode) {
                BatchFieldSetup f;
                if (mode == kSortColumn) { f.a = L"第几列"; f.b = L"分隔符（留空自动识别）"; f.bCue = L"Tab、逗号或空格自动识别；\\t 表示 Tab"; }
                if (mode != kSortShuffle && mode != kSortReverse) f.x = L"降序（从大到小）";
                if (mode == kSortText) f.y = L"忽略大小写";
                f.z = L"去掉空行";
                return f;
            };
            sort.transform = SortTransform;
            list.push_back(sort);
        }
        {
            BatchToolSpec dedupe;
            dedupe.title = L"去重";
            dedupe.modes = {L"保留第一次出现的行", L"保留最后一次出现的行", L"只保留有重复的行（每种一行）", L"删除所有有重复的行（只留唯一行）", L"统计每行出现次数"};
            dedupe.defaults.z = true;
            dedupe.fields = [](int) {
                BatchFieldSetup f;
                f.x = L"忽略大小写";
                f.y = L"忽略行首行尾空白";
                f.z = L"空行不参与去重（原样保留）";
                return f;
            };
            dedupe.transform = DedupeTransform;
            list.push_back(dedupe);
        }
        {
            BatchToolSpec insert;
            insert.title = L"批量插入";
            insert.modes = {L"在第 N 行之前插入一行", L"在第 N 行之后插入一行", L"每隔 N 行插入一行", L"每行之后插入一行",
                            L"在每行第 N 个字符处插入文字", L"在开头插入", L"在末尾插入"};
            insert.defaults.a = L"1";
            insert.defaults.c = L"1";
            insert.defaults.b = L"";
            insert.fields = [](int mode) {
                BatchFieldSetup f;
                if (mode == kInsertBeforeLine || mode == kInsertAfterLine) f.a = L"N（行号）";
                else if (mode == kInsertEveryN) f.a = L"每隔 N 行";
                else if (mode == kInsertAtColumn) f.a = L"N（第几个字符之后，0 为行首）";
                f.b = L"插入内容";
                f.bCue = L"\\n 换行，{n} 递增序号，{line} 原行内容；留空为插入空行";
                f.c = L"{n} 起始值";
                if (mode == kInsertEveryN || mode == kInsertAfterEach || mode == kInsertAtColumn) f.x = L"跳过空行";
                return f;
            };
            insert.transform = InsertTransform;
            list.push_back(insert);
        }
        {
            BatchToolSpec numbering;
            numbering.title = L"序号";
            numbering.modes = {L"添加序号", L"重新编号（先去掉行首已有序号）", L"删除行首序号"};
            numbering.defaults.a = L"{n}. ";
            numbering.defaults.b = L"1";
            numbering.defaults.c = L"1";
            numbering.defaults.x = true;
            numbering.fields = [](int mode) {
                BatchFieldSetup f;
                if (mode != kNumberRemove) {
                    f.a = L"格式";
                    f.aCue = L"{n} 数字 {n:3} 补零 {cn} 一二三 {a}/{A} 字母 {i}/{I} 罗马 {circle} ①";
                    f.b = L"起始值";
                    f.c = L"步长";
                    f.x = L"跳过空行（不编号）";
                    f.y = L"加在行尾";
                }
                return f;
            };
            numbering.transform = NumberTransform;
            list.push_back(numbering);
        }
        return list;
    }();
    return specs;
}

// ---- The shared dialog -------------------------------------------------------------------

std::vector<BatchValues> g_batchToolValues;  // last values per tool

struct BatchDialogState {
    const BatchToolSpec* spec = nullptr;
    BatchValues values;
    HWND mode = nullptr, scope = nullptr, a = nullptr, b = nullptr, c = nullptr, x = nullptr, y = nullptr, z = nullptr;
    HWND aLabel = nullptr, bLabel = nullptr, cLabel = nullptr, summary = nullptr, before = nullptr, after = nullptr;
    bool done = false, accepted = false, populating = false;
};

enum : int { kBtMode = 50301, kBtScope, kBtA, kBtB, kBtC, kBtX, kBtY, kBtZ, kBtSummary };

void BatchDialogRead(BatchDialogState& state) {
    state.values.mode = static_cast<int>(std::max<LRESULT>(0, SendMessageW(state.mode, CB_GETCURSEL, 0, 0)));
    state.values.scope = static_cast<PrefixSuffixScope>(std::max<LRESULT>(0, SendMessageW(state.scope, CB_GETCURSEL, 0, 0)));
    state.values.a = GetWindowTextValue(state.a);
    state.values.b = GetWindowTextValue(state.b);
    state.values.c = GetWindowTextValue(state.c);
    state.values.x = SendMessageW(state.x, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.values.y = SendMessageW(state.y, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.values.z = SendMessageW(state.z, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void BatchDialogFields(BatchDialogState& state) {
    const BatchFieldSetup f = state.spec->fields(state.values.mode);
    const auto field = [](HWND label, HWND edit, const std::wstring& text, const std::wstring& cue) {
        SetWindowTextW(label, text.c_str());
        ShowWindow(label, text.empty() ? SW_HIDE : SW_SHOW);
        ShowWindow(edit, text.empty() ? SW_HIDE : SW_SHOW);
        SendMessageW(edit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(cue.c_str()));
    };
    field(state.aLabel, state.a, f.a, f.aCue);
    field(state.bLabel, state.b, f.b, f.bCue);
    field(state.cLabel, state.c, f.c, f.cCue);
    const auto box = [](HWND check, const std::wstring& text) {
        ShowWindow(check, text.empty() ? SW_HIDE : SW_SHOW);
        SetWindowTextW(check, text.c_str());
    };
    box(state.x, f.x);
    box(state.y, f.y);
    box(state.z, f.z);
}

std::vector<std::wstring> PreviewLines(const std::wstring& text) {
    std::vector<std::wstring> lines = SplitLines(text);
    if (lines.size() > 500) { lines.resize(500); lines.push_back(L"……（只显示前 500 行）"); }
    return lines;
}

void BatchDialogRefresh(BatchDialogState& state) {
    if (state.populating) return;
    BatchDialogRead(state);
    BatchDialogFields(state);
    std::wstring summary, error, beforeText, afterText;
    int tabs = 0;
    for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
        if (state.values.scope != PrefixSuffixScope::AllDocuments && index != g_app.activeIndex) continue;
        CHARRANGE range{};
        std::wstring source;
        if (!BatchDeleteSource(index, state.values.scope, range, source)) continue;
        std::wstring itemSummary;
        const std::wstring result = state.spec->transform(source, state.values, itemSummary, error);
        if (!error.empty()) break;
        ++tabs;
        if (index == g_app.activeIndex) { summary = itemSummary; beforeText = source; afterText = result; }
    }
    if (state.values.scope == PrefixSuffixScope::AllDocuments && error.empty()) summary += L"（共 " + std::to_wstring(tabs) + L" 个标签；预览为当前标签）";
    if (state.values.scope == PrefixSuffixScope::Selection && error.empty()) summary += L"（只处理选中的行）";
    SetWindowTextW(state.summary, error.empty() ? summary.c_str() : error.c_str());
    SetWindowTextW(state.before, JoinLines(PreviewLines(beforeText), L"\r\n").c_str());
    SetWindowTextW(state.after, error.empty() ? JoinLines(PreviewLines(afterText), L"\r\n").c_str() : L"");
}

void BatchDialogApply(const BatchToolSpec& spec, const BatchValues& values) {
    std::wstring error;
    int changedTabs = 0;
    std::wstring lastSummary;
    g_app.loading = true;
    for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
        if (values.scope != PrefixSuffixScope::AllDocuments && index != g_app.activeIndex) continue;
        CHARRANGE range{};
        std::wstring source;
        if (!BatchDeleteSource(index, values.scope, range, source)) continue;
        std::wstring summary;
        const std::wstring result = spec.transform(source, values, summary, error);
        if (!error.empty()) break;
        if (result == source) continue;
        TabDocument& document = g_app.documents[static_cast<size_t>(index)];
        SendMessageW(document.editor, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&range));
        ReplaceEditorSelection(document.editor, result);  // one undo step
        { const std::wstring loaded = GetEditorRawText(document.editor); document.textHash = HashText(loaded); document.logicalLineCount = CountRealLines(loaded); document.textLength = static_cast<LONG>(loaded.size()); }
        document.modified = true;
        document.syntaxStale = true;
        MarkRecoveryDirty(index);
        UpdateTabTitle(index);
        ++changedTabs;
        lastSummary = summary;
    }
    g_app.loading = false;
    if (!error.empty()) { MessageBoxW(g_app.window, error.c_str(), kWindowTitle, MB_ICONWARNING); return; }
    if (!changedTabs) { ShowNotice(L"内容没有变化"); return; }
    SetTimer(g_app.window, kTimerHighlight, kHighlightDelayMs, nullptr);
    RefreshGutter();
    UpdateStatusBar();
    SetMenuState();
    ShowNotice(std::wstring(spec.title) + L"：" + lastSummary + (changedTabs > 1 ? L"（" + std::to_wstring(changedTabs) + L" 个标签）" : L"") + L"，可用 Ctrl+Z 撤销");
}

LRESULT CALLBACK BatchDialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<BatchDialogState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
    case WM_CREATE: {
        state = static_cast<BatchDialogState*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        const auto font = [](HWND control, HFONT f) { SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE); return control; };
        const auto label = [&](const wchar_t* text, int x, int y, int width) {
            return font(CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, Scale(x), Scale(y), Scale(width), Scale(22), window, nullptr, g_app.instance, nullptr), g_app.uiFont);
        };
        const auto combo = [&](int id, int x, int y, int width) {
            HWND control = font(CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                Scale(x), Scale(y), Scale(width), Scale(360), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr), g_app.uiFont);
            if (g_app.darkTheme) SetWindowTheme(control, L"DarkMode_CFD", nullptr);
            return control;
        };
        const auto edit = [&](int id, int x, int y, int width, int height = 26, DWORD style = ES_AUTOHSCROLL) {
            HWND control = font(CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                Scale(x), Scale(y), Scale(width), Scale(height), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr), g_app.uiFont);
            SetWindowTheme(control, g_app.darkTheme ? L"DarkMode_CFD" : L"Explorer", nullptr);
            return control;
        };
        const auto check = [&](int id, int x, int y, int width) {
            HWND control = font(CreateWindowExW(0, L"BUTTON", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                Scale(x), Scale(y), Scale(width), Scale(24), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr), g_app.uiFont);
            ThemeCheckbox(control);
            return control;
        };
        label(L"处理方式", 16, 14, 200);
        state->mode = combo(kBtMode, 16, 36, 380);
        for (const std::wstring& name : state->spec->modes) SendMessageW(state->mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
        label(L"处理范围", 412, 14, 200);
        state->scope = combo(kBtScope, 412, 36, 260);
        for (const wchar_t* item : {L"当前选中文本（按整行）", L"当前文档", L"所有已打开文档"}) SendMessageW(state->scope, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
        state->aLabel = label(L"", 16, 78, 280);
        state->a = edit(kBtA, 16, 100, 280);
        state->bLabel = label(L"", 312, 78, 400);
        state->b = edit(kBtB, 312, 100, 404);
        state->cLabel = label(L"", 732, 78, 144);
        state->c = edit(kBtC, 732, 100, 144);
        state->x = check(kBtX, 16, 136, 270);
        state->y = check(kBtY, 296, 136, 270);
        state->z = check(kBtZ, 576, 136, 300);
        state->summary = font(CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, Scale(16), Scale(172), Scale(860), Scale(22),
            window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kBtSummary)), g_app.instance, nullptr), g_app.uiFont);
        label(L"处理前", 16, 202, 420);
        label(L"处理后", 452, 202, 420);
        state->before = edit(0, 16, 224, 424, 330, ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_HSCROLL | ES_AUTOHSCROLL);
        state->after = edit(0, 452, 224, 424, 330, ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_HSCROLL | ES_AUTOHSCROLL);
        SendMessageW(state->before, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.editorFont), TRUE);
        for (HWND view : {state->before, state->after}) SetWindowTheme(view, g_app.darkTheme ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        SendMessageW(state->after, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.editorFont), TRUE);
        HWND ok = font(CreateWindowExW(0, L"BUTTON", L"执行", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            Scale(684), Scale(570), Scale(92), Scale(30), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), g_app.instance, nullptr), g_app.uiFont);
        HWND cancel = font(CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            Scale(784), Scale(570), Scale(92), Scale(30), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), g_app.instance, nullptr), g_app.uiFont);
        ThemePushButtons({ok, cancel});
        label(L"执行后可用 Ctrl+Z 一步撤销", 16, 576, 400);
        state->populating = true;
        SendMessageW(state->mode, CB_SETCURSEL, static_cast<WPARAM>(state->values.mode), 0);
        SendMessageW(state->scope, CB_SETCURSEL, static_cast<WPARAM>(state->values.scope), 0);
        SetWindowTextW(state->a, state->values.a.c_str());
        SetWindowTextW(state->b, state->values.b.c_str());
        SetWindowTextW(state->c, state->values.c.c_str());
        SendMessageW(state->x, BM_SETCHECK, state->values.x ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(state->y, BM_SETCHECK, state->values.y ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(state->z, BM_SETCHECK, state->values.z ? BST_CHECKED : BST_UNCHECKED, 0);
        state->populating = false;
        BatchDialogRefresh(*state);
        return 0;
    }
    case WM_TIMER:
        if (wParam == 1) { KillTimer(window, 1); BatchDialogRefresh(*state); return 0; }
        break;
    case WM_COMMAND:
        if (!state) break;
        if (LOWORD(wParam) == IDOK) { BatchDialogRead(*state); state->accepted = true; state->done = true; return 0; }
        if (LOWORD(wParam) == IDCANCEL) { state->done = true; return 0; }
        if (HIWORD(wParam) == CBN_SELCHANGE || HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == BN_CLICKED) SetTimer(window, 1, 150, nullptr);
        return 0;
    case WM_CLOSE:
        if (state) state->done = true;
        return 0;
    case WM_ERASEBKGND: {
        RECT client{};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, g_app.windowBrush);
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        const ThemePalette& palette = CurrentPalette();
        const HWND control = reinterpret_cast<HWND>(lParam);
        const bool box = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX || control == state->before || control == state->after;
        bool problem = false;
        if (control == state->summary) {
            const std::wstring text = GetWindowTextValue(control);
            problem = text.find(L"填写") != std::wstring::npos || text.find(L"应在") != std::wstring::npos || text.find(L"不能") != std::wstring::npos ||
                      text.find(L"至少") != std::wstring::npos || text.find(L"要有") != std::wstring::npos || text.find(L"从 1 开始") != std::wstring::npos;
        }
        SetTextColor(dc, problem ? (g_app.darkTheme ? RGB(244, 112, 103) : RGB(190, 30, 30)) : control == state->summary ? palette.statusText : palette.controlText);
        SetBkColor(dc, box ? palette.controlBackground : palette.windowBackground);
        return reinterpret_cast<LRESULT>(box ? g_app.controlBrush : g_app.windowBrush);
    }
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenBatchToolDialog(int tool) {
    if (!ActiveDocument()) return;
    const std::vector<BatchToolSpec>& specs = BatchToolSpecs();
    if (tool < 0 || tool >= static_cast<int>(specs.size())) return;
    if (g_batchToolValues.size() != specs.size()) {
        g_batchToolValues.clear();
        for (const BatchToolSpec& spec : specs) g_batchToolValues.push_back(spec.defaults);
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSW klass{};
        klass.hInstance = g_app.instance;
        klass.lpfnWndProc = Guarded<BatchDialogProc>;
        klass.lpszClassName = L"MCnotepadBatchTool";
        klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        registered = RegisterClassW(&klass) != 0;
    }
    BatchDialogState state;
    state.spec = &specs[static_cast<size_t>(tool)];
    state.values = g_batchToolValues[static_cast<size_t>(tool)];
    CHARRANGE selection{};
    SendMessageW(ActiveDocument()->editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    if (selection.cpMax > selection.cpMin && state.values.scope == PrefixSuffixScope::CurrentDocument) state.values.scope = PrefixSuffixScope::Selection;
    RECT owner{};
    GetWindowRect(g_app.window, &owner);
    RECT frame{0, 0, Scale(892), Scale(616)};
    AdjustWindowRectExForDpi(&frame, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME, g_app.dpi);
    const int width = frame.right - frame.left, height = frame.bottom - frame.top;
    const std::wstring title = std::wstring(L"批量处理：") + state.spec->title;
    HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"MCnotepadBatchTool", title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU, owner.left + (owner.right - owner.left - width) / 2,
        owner.top + (owner.bottom - owner.top - height) / 2, width, height, g_app.window, nullptr, g_app.instance, &state);
    if (!dialog) return;
    ApplyWindowFrameTheme(dialog);
    EnableWindow(g_app.window, FALSE);
    ShowWindow(dialog, SW_SHOW);
    MSG message{};
    ModalScope modalScope;
    while (!state.done && GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dialog, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    }
    if (message.message == WM_QUIT) PostQuitMessage(static_cast<int>(message.wParam));
    EnableWindow(g_app.window, TRUE);
    DestroyWindow(dialog);
    SetForegroundWindow(g_app.window);
    if (state.accepted) {
        BatchValues remembered = state.values;
        if (remembered.scope == PrefixSuffixScope::Selection) remembered.scope = PrefixSuffixScope::CurrentDocument;
        g_batchToolValues[static_cast<size_t>(tool)] = remembered;
        BatchDialogApply(*state.spec, state.values);
    }
    if (TabDocument* document = ActiveDocument()) SetFocus(document->editor);
}

// ===========================================================================
// Batch rename files: pick a folder and a rule, see old -> new for every file,
// then rename in two passes (through temporary names, so "a"->"b" and
// "b"->"a" work) with the last rename undoable.
// ===========================================================================

enum RenameMode { kRenReplace, kRenAffix, kRenTemplate, kRenExtension, kRenLower, kRenUpper, kRenTrimStart, kRenTrimEnd, kRenModeCount };

struct RenameRule {
    int mode = kRenReplace;
    std::wstring a, b, c = L"1";
    bool regex = false, matchCase = false, withExtension = false;
};

struct RenameItem {
    std::wstring folder;   // full folder path, no trailing slash
    std::wstring name;     // current file name
    std::wstring target;   // new file name
    std::wstring status;   // empty: will be renamed
    bool change = false;
    FILETIME modified{};
};

std::wstring RenameStem(const std::wstring& name) { const size_t dot = name.rfind(L'.'); return dot == std::wstring::npos || dot == 0 ? name : name.substr(0, dot); }
std::wstring RenameExt(const std::wstring& name) { const size_t dot = name.rfind(L'.'); return dot == std::wstring::npos || dot == 0 ? std::wstring() : name.substr(dot); }

std::wstring RenameFillTemplate(const std::wstring& pattern, int number, const RenameItem& item) {
    std::wstring out = pattern;
    const auto replaceAll = [&](const std::wstring& key, const std::wstring& value) {
        for (size_t at = out.find(key); at != std::wstring::npos; at = out.find(key, at + value.size())) out.replace(at, key.size(), value);
    };
    replaceAll(L"{name}", RenameStem(item.name));
    std::wstring ext = RenameExt(item.name);
    replaceAll(L"{ext}", ext.empty() ? ext : ext.substr(1));
    const size_t slash = item.folder.find_last_of(L"\\/");
    replaceAll(L"{parent}", slash == std::wstring::npos ? item.folder : item.folder.substr(slash + 1));
    SYSTEMTIME utc{}, local{};
    FileTimeToSystemTime(&item.modified, &utc);
    SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local);
    wchar_t date[16]{};
    swprintf_s(date, L"%04u%02u%02u", local.wYear, local.wMonth, local.wDay);
    replaceAll(L"{date}", date);
    return FillNumberTemplate(out, number);
}

// Works out every target name and its status. Returns how many files change.
int ComputeRenameTargets(std::vector<RenameItem>& items, const RenameRule& rule, std::wstring& error) {
    error.clear();
    UserRegex pattern;
    if (rule.mode == kRenReplace && rule.regex && !rule.a.empty()) {
        try {
            pattern.Assign(rule.a, rule.matchCase ? std::regex_constants::ECMAScript : std::regex_constants::ECMAScript | std::regex_constants::icase);
        } catch (const std::regex_error& ex) { error = L"正则表达式有误：" + RegexErrorText(ex); return 0; }
    }
    int number = BatchInt(rule.c, 1);
    for (RenameItem& item : items) {
        const bool whole = rule.withExtension || rule.mode == kRenExtension;
        std::wstring part = whole ? item.name : RenameStem(item.name);
        const std::wstring keep = whole ? std::wstring() : RenameExt(item.name);
        switch (rule.mode) {
        case kRenReplace:
            if (rule.a.empty()) break;
            if (rule.regex) part = pattern.Replace(part, rule.b);
            else if (rule.matchCase) {
                for (size_t at = part.find(rule.a); at != std::wstring::npos; at = part.find(rule.a, at + rule.b.size())) part.replace(at, rule.a.size(), rule.b);
            } else {
                const std::wstring needle = BatchLower(rule.a);
                for (size_t at = BatchLower(part).find(needle); at != std::wstring::npos; at = BatchLower(part).find(needle, at + rule.b.size())) part.replace(at, rule.a.size(), rule.b);
            }
            break;
        case kRenAffix:
            part = RenameFillTemplate(rule.a, number, item) + part + RenameFillTemplate(rule.b, number, item);
            ++number;
            break;
        case kRenTemplate:
            part = RenameFillTemplate(rule.a.empty() ? L"{name}" : rule.a, number++, item);
            break;
        case kRenExtension: {
            std::wstring ext = TrimCopy(rule.a);
            while (!ext.empty() && ext.front() == L'.') ext.erase(ext.begin());
            part = RenameStem(item.name) + (ext.empty() ? L"" : L"." + ext);
            break;
        }
        case kRenLower: part = BatchLower(part); break;
        case kRenUpper: for (wchar_t& ch : part) ch = static_cast<wchar_t>(towupper(ch)); break;
        case kRenTrimStart: part.erase(0, std::min(part.size(), static_cast<size_t>(std::max(0, BatchInt(rule.a, 0))))); break;
        case kRenTrimEnd: part.erase(part.size() - std::min(part.size(), static_cast<size_t>(std::max(0, BatchInt(rule.a, 0))))); break;
        default: break;
        }
        item.target = part + keep;
        item.status.clear();
        item.change = item.target != item.name;
    }
    // Problems: bad characters, empty names, two files ending up with the
    // same name, or a name already taken by a file that is not renamed.
    std::unordered_map<std::wstring, int> targets;
    for (const RenameItem& item : items) ++targets[BatchLower(item.folder + L"\\" + item.target)];
    std::unordered_set<std::wstring> moving;
    for (const RenameItem& item : items) if (item.change) moving.insert(BatchLower(item.folder + L"\\" + item.name));
    int changes = 0;
    for (RenameItem& item : items) {
        if (!item.change) { item.status = L"不变"; continue; }
        const std::wstring stem = RenameStem(item.target);
        if (TrimCopy(item.target).empty() || item.target == L"." || item.target == L"..") item.status = L"名称为空";
        else if (item.target.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos || std::any_of(item.target.begin(), item.target.end(), [](wchar_t ch) { return ch < 32; }))
            item.status = L"含非法字符 \\ / : * ? \" < > |";
        else if (item.target.back() == L'.' || item.target.back() == L' ') item.status = L"不能以点或空格结尾";
        else if (targets[BatchLower(item.folder + L"\\" + item.target)] > 1) item.status = L"重名冲突";
        else {
            const std::wstring full = item.folder + L"\\" + item.target;
            const bool caseOnly = BatchLower(item.target) == BatchLower(item.name);
            if (!caseOnly && GetFileAttributesW(full.c_str()) != INVALID_FILE_ATTRIBUTES && !moving.count(BatchLower(full))) item.status = L"已存在同名文件";
        }
        if (item.status.empty()) ++changes;
    }
    return changes;
}


std::wstring RenameErrorText() {
    const DWORD code = GetLastError();
    wchar_t* buffer = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);
    std::wstring text = buffer ? TrimCopy(buffer) : L"错误 " + std::to_wstring(code);
    if (buffer) LocalFree(buffer);
    return text;
}

struct RenameUndo { std::wstring from, to; };  // renamed from -> to
std::vector<RenameUndo> g_lastRename;
RenameRule g_lastRenameRule;
std::wstring g_lastRenameFolder, g_lastRenameFilter = L"*.*";
bool g_lastRenameSubfolders = false;

// Renames pairs in two passes through temporary names; on a failure every
// file already moved is put back. Returns an error, empty on success.
std::wstring RenamePairs(const std::vector<RenameUndo>& pairs) {
    std::vector<std::wstring> temps(pairs.size());
    size_t first = 0;
    std::wstring error;
    const DWORD stamp = GetTickCount();
    for (; first < pairs.size(); ++first) {
        temps[first] = pairs[first].from + L".mcren" + std::to_wstring(stamp) + L"_" + std::to_wstring(first);
        if (!MoveFileExW(pairs[first].from.c_str(), temps[first].c_str(), 0)) { error = L"无法重命名 " + pairs[first].from + L"：" + RenameErrorText(); break; }
    }
    if (!error.empty()) {
        for (size_t i = 0; i < first; ++i) MoveFileExW(temps[i].c_str(), pairs[i].from.c_str(), 0);
        return error;
    }
    size_t second = 0;
    for (; second < pairs.size(); ++second) {
        if (!MoveFileExW(temps[second].c_str(), pairs[second].to.c_str(), 0)) { error = L"无法重命名为 " + pairs[second].to + L"：" + RenameErrorText(); break; }
    }
    if (!error.empty()) {
        for (size_t i = 0; i < second; ++i) MoveFileExW(pairs[i].to.c_str(), pairs[i].from.c_str(), 0);
        for (size_t i = second; i < pairs.size(); ++i) MoveFileExW(temps[i].c_str(), pairs[i].from.c_str(), 0);
    }
    return error;
}

// Open tabs follow their files to the new names.
void RenameFollowTabs(const std::vector<RenameUndo>& pairs) {
    for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
        TabDocument& document = g_app.documents[static_cast<size_t>(index)];
        if (document.path.empty()) continue;
        for (const RenameUndo& pair : pairs) {
            if (_wcsicmp(document.path.c_str(), pair.from.c_str()) != 0) continue;
            document.path = pair.to;
            document.title = fs::path(pair.to).filename().wstring();
            MarkRecoveryDirty(index);
            UpdateTabTitle(index);
            break;
        }
    }
    UpdateStatusBar();
}

struct RenameDialogState {
    HWND folder = nullptr, filter = nullptr, subfolders = nullptr, mode = nullptr, a = nullptr, b = nullptr, c = nullptr;
    HWND aLabel = nullptr, bLabel = nullptr, cLabel = nullptr, regex = nullptr, matchCase = nullptr, withExtension = nullptr;
    HWND list = nullptr, summary = nullptr, undo = nullptr, apply = nullptr;
    std::vector<RenameItem> items;
    std::wstring scannedFolder, scannedFilter;
    bool scannedSubfolders = false, truncated = false;
    RenameRule rule;
    int changes = 0;
    std::wstring error;
    bool done = false, populating = false;
};

enum : int { kRnFolder = 50401, kRnBrowse, kRnFilter, kRnSub, kRnMode, kRnA, kRnB, kRnC, kRnRegex, kRnCase, kRnExt, kRnList, kRnSummary, kRnUndo };

void RenameScan(RenameDialogState& state, const std::wstring& folder, const std::wstring& filter, bool subfolders) {
    state.items.clear();
    state.truncated = false;
    state.scannedFolder = folder;
    state.scannedFilter = filter;
    state.scannedSubfolders = subfolders;
    std::wstring root = TrimCopy(folder);
    while (root.size() > 3 && (root.back() == L'\\' || root.back() == L'/')) root.pop_back();
    if (root.empty() || !(GetFileAttributesW(root.c_str()) & FILE_ATTRIBUTE_DIRECTORY) || GetFileAttributesW(root.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    std::wstring spec = TrimCopy(filter);
    if (spec.empty()) spec = L"*.*";
    std::replace(spec.begin(), spec.end(), L',', L';');
    std::vector<std::wstring> folders{root};
    for (size_t next = 0; next < folders.size() && state.items.size() < 20000; ++next) {
        WIN32_FIND_DATAW data{};
        HANDLE find = FindFirstFileExW((folders[next] + L"\\*").c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (find == INVALID_HANDLE_VALUE) continue;
        do {
            const std::wstring name = data.cFileName;
            if (name == L"." || name == L"..") continue;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (subfolders && !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) folders.push_back(folders[next] + L"\\" + name);
                continue;
            }
            if (PathMatchSpecExW(name.c_str(), spec.c_str(), PMSF_MULTIPLE) != S_OK) continue;
            RenameItem item;
            item.folder = folders[next];
            item.name = name;
            item.modified = data.ftLastWriteTime;
            state.items.push_back(std::move(item));
            if (state.items.size() >= 20000) { state.truncated = true; break; }
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    std::stable_sort(state.items.begin(), state.items.end(), [](const RenameItem& x, const RenameItem& y) {
        const int folder = StrCmpLogicalW(x.folder.c_str(), y.folder.c_str());
        return folder != 0 ? folder < 0 : StrCmpLogicalW(x.name.c_str(), y.name.c_str()) < 0;
    });
}

void RenameDialogRefresh(RenameDialogState& state) {
    if (state.populating) return;
    const std::wstring folder = GetWindowTextValue(state.folder), filter = GetWindowTextValue(state.filter);
    const bool subfolders = SendMessageW(state.subfolders, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (folder != state.scannedFolder || filter != state.scannedFilter || subfolders != state.scannedSubfolders) RenameScan(state, folder, filter, subfolders);
    RenameRule& rule = state.rule;
    rule.mode = static_cast<int>(std::max<LRESULT>(0, SendMessageW(state.mode, CB_GETCURSEL, 0, 0)));
    rule.a = GetWindowTextValue(state.a);
    rule.b = GetWindowTextValue(state.b);
    rule.c = GetWindowTextValue(state.c);
    rule.regex = SendMessageW(state.regex, BM_GETCHECK, 0, 0) == BST_CHECKED;
    rule.matchCase = SendMessageW(state.matchCase, BM_GETCHECK, 0, 0) == BST_CHECKED;
    rule.withExtension = SendMessageW(state.withExtension, BM_GETCHECK, 0, 0) == BST_CHECKED;

    // Field labels for this mode.
    std::wstring a, b, c, aCue, bCue;
    switch (rule.mode) {
    case kRenReplace: a = L"查找"; b = L"替换为"; bCue = L"正则时可用 $1 $2 引用分组"; break;
    case kRenAffix: a = L"前缀"; b = L"后缀（加在扩展名之前）"; c = L"{n} 起始值"; aCue = L"可用 {n} {n:3} {date} {parent}"; break;
    case kRenTemplate: a = L"新名称模板"; c = L"{n} 起始值"; aCue = L"{name} 原名 {n:3} 序号 {date} 修改日期 {parent} 所在文件夹"; break;
    case kRenExtension: a = L"新扩展名（留空去掉扩展名）"; aCue = L"例如 txt 或 .md"; break;
    case kRenTrimStart: a = L"删除开头几个字符"; break;
    case kRenTrimEnd: a = L"删除末尾几个字符"; break;
    default: break;
    }
    const auto field = [](HWND label, HWND edit, const std::wstring& text, const std::wstring& cue) {
        SetWindowTextW(label, text.c_str());
        ShowWindow(label, text.empty() ? SW_HIDE : SW_SHOW);
        ShowWindow(edit, text.empty() ? SW_HIDE : SW_SHOW);
        SendMessageW(edit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(cue.c_str()));
    };
    field(state.aLabel, state.a, a, aCue);
    field(state.bLabel, state.b, b, bCue);
    field(state.cLabel, state.c, c, L"");
    ShowWindow(state.regex, rule.mode == kRenReplace ? SW_SHOW : SW_HIDE);
    ShowWindow(state.matchCase, rule.mode == kRenReplace ? SW_SHOW : SW_HIDE);
    ShowWindow(state.withExtension, rule.mode == kRenReplace || rule.mode == kRenLower || rule.mode == kRenUpper ? SW_SHOW : SW_HIDE);

    state.changes = ComputeRenameTargets(state.items, rule, state.error);
    int problems = 0;
    for (const RenameItem& item : state.items) if (item.change && !item.status.empty()) ++problems;
    std::wstring summary;
    if (!state.error.empty()) summary = state.error;
    else if (state.items.empty()) summary = TrimCopy(folder).empty() ? L"选择一个文件夹" : L"这个文件夹里没有符合筛选条件的文件";
    else {
        summary = L"共 " + std::to_wstring(state.items.size()) + L" 个文件，将重命名 " + std::to_wstring(state.changes) + L" 个";
        if (problems) summary += L"；" + std::to_wstring(problems) + L" 个有问题（红色），需先解决才能执行";
        if (state.truncated) summary += L"；只列出前 20000 个文件";
    }
    SetWindowTextW(state.summary, summary.c_str());
    EnableWindow(state.apply, state.error.empty() && state.changes > 0 && problems == 0);
    ListView_SetItemCountEx(state.list, static_cast<int>(state.items.size()), LVSICF_NOSCROLL);
    InvalidateRect(state.list, nullptr, FALSE);
}

void RenameBrowse(RenameDialogState& state) {
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(L"选择要批量重命名的文件夹");
    IShellItem* current = nullptr;
    const std::wstring now = GetWindowTextValue(state.folder);
    if (!now.empty() && SUCCEEDED(SHCreateItemFromParsingName(now.c_str(), nullptr, IID_PPV_ARGS(&current)))) { dialog->SetFolder(current); current->Release(); }
    if (SUCCEEDED(dialog->Show(GetParent(state.list)))) {
        IShellItem* result = nullptr;
        if (SUCCEEDED(dialog->GetResult(&result))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &path))) { SetWindowTextW(state.folder, path); CoTaskMemFree(path); }
            result->Release();
        }
    }
    dialog->Release();
}

void RenameApply(RenameDialogState& state) {
    RenameDialogRefresh(state);
    std::vector<RenameUndo> pairs;
    for (const RenameItem& item : state.items) {
        if (!item.change) continue;
        if (!item.status.empty()) return;
        pairs.push_back({item.folder + L"\\" + item.name, item.folder + L"\\" + item.target});
    }
    if (pairs.empty()) return;
    const std::wstring question = L"将重命名 " + std::to_wstring(pairs.size()) + L" 个文件，确定吗？\n\n执行后可在本窗口点“撤销上次重命名”恢复。";
    if (MessageBoxW(GetParent(state.list), question.c_str(), kWindowTitle, MB_ICONQUESTION | MB_OKCANCEL) != IDOK) return;
    const std::wstring error = RenamePairs(pairs);
    if (!error.empty()) { MessageBoxW(GetParent(state.list), (error + L"\n\n所有文件已恢复为原来的名称。").c_str(), kWindowTitle, MB_ICONWARNING); return; }
    g_lastRename = pairs;
    RenameFollowTabs(pairs);
    EnableWindow(state.undo, TRUE);
    state.scannedFolder.clear();  // rescan
    RenameDialogRefresh(state);
    SetWindowTextW(state.summary, (L"已重命名 " + std::to_wstring(pairs.size()) + L" 个文件，可点“撤销上次重命名”恢复").c_str());
}

void RenameUndoLast(RenameDialogState& state) {
    if (g_lastRename.empty()) return;
    std::vector<RenameUndo> back;
    for (const RenameUndo& pair : g_lastRename) back.push_back({pair.to, pair.from});
    const std::wstring question = L"把上次重命名的 " + std::to_wstring(back.size()) + L" 个文件改回原来的名称？";
    if (MessageBoxW(GetParent(state.list), question.c_str(), kWindowTitle, MB_ICONQUESTION | MB_OKCANCEL) != IDOK) return;
    const std::wstring error = RenamePairs(back);
    if (!error.empty()) { MessageBoxW(GetParent(state.list), (error + L"\n\n文件保持当前名称。").c_str(), kWindowTitle, MB_ICONWARNING); return; }
    RenameFollowTabs(back);
    g_lastRename.clear();
    EnableWindow(state.undo, FALSE);
    state.scannedFolder.clear();
    RenameDialogRefresh(state);
    SetWindowTextW(state.summary, (L"已撤销，" + std::to_wstring(back.size()) + L" 个文件恢复为原来的名称").c_str());
}

LRESULT CALLBACK RenameDialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<RenameDialogState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
    case WM_CREATE: {
        state = static_cast<RenameDialogState*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        const auto font = [](HWND control) { SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE); return control; };
        const auto child = [&](const wchar_t* klass, const wchar_t* text, DWORD style, int id, int x, int y, int width, int height, DWORD exStyle = 0) {
            return font(CreateWindowExW(exStyle, klass, text, WS_CHILD | WS_VISIBLE | style, Scale(x), Scale(y), Scale(width), Scale(height), window,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr));
        };
        const auto label = [&](const wchar_t* text, int x, int y, int width) { return child(L"STATIC", text, SS_NOPREFIX | SS_ENDELLIPSIS, 0, x, y, width, 22); };
        const auto edit = [&](int id, int x, int y, int width) {
            HWND control = child(L"EDIT", nullptr, WS_TABSTOP | ES_AUTOHSCROLL, id, x, y, width, 26, WS_EX_CLIENTEDGE);
            SetWindowTheme(control, g_app.darkTheme ? L"DarkMode_CFD" : L"Explorer", nullptr);
            return control;
        };
        const auto check = [&](const wchar_t* text, int id, int x, int y, int width) {
            HWND control = child(L"BUTTON", text, WS_TABSTOP | BS_AUTOCHECKBOX, id, x, y, width, 24);
            ThemeCheckbox(control);
            return control;
        };
        label(L"文件夹", 16, 14, 200);
        state->folder = edit(kRnFolder, 16, 36, 560);
        HWND browse = child(L"BUTTON", L"浏览...", WS_TABSTOP, kRnBrowse, 584, 34, 84, 30);
        label(L"筛选（如 *.jpg;*.png）", 684, 14, 200);
        state->filter = edit(kRnFilter, 684, 36, 150);
        state->subfolders = check(L"含子文件夹", kRnSub, 846, 37, 130);
        label(L"重命名方式", 16, 74, 200);
        state->mode = child(L"COMBOBOX", nullptr, WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, kRnMode, 16, 96, 220, 360);
        if (g_app.darkTheme) SetWindowTheme(state->mode, L"DarkMode_CFD", nullptr);
        for (const wchar_t* item : {L"查找替换", L"添加前缀 / 后缀", L"按模板重新命名（序号）", L"修改扩展名", L"全部小写", L"全部大写", L"删除开头 N 个字符", L"删除末尾 N 个字符"})
            SendMessageW(state->mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
        state->aLabel = label(L"", 252, 74, 330);
        state->a = edit(kRnA, 252, 96, 330);
        state->bLabel = label(L"", 598, 74, 250);
        state->b = edit(kRnB, 598, 96, 250);
        state->cLabel = label(L"", 864, 74, 112);
        state->c = edit(kRnC, 864, 96, 112);
        state->regex = check(L"正则表达式", kRnRegex, 16, 132, 140);
        state->matchCase = check(L"区分大小写", kRnCase, 166, 132, 140);
        state->withExtension = check(L"连扩展名一起处理", kRnExt, 316, 132, 200);
        state->summary = child(L"STATIC", nullptr, SS_NOPREFIX | SS_ENDELLIPSIS, kRnSummary, 16, 166, 960, 22);
        state->list = child(WC_LISTVIEWW, nullptr, WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA | LVS_SHOWSELALWAYS, kRnList, 16, 194, 960, 380, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(state->list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        const ThemePalette& palette = CurrentPalette();
        SetWindowTheme(state->list, g_app.darkTheme ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        ListView_SetBkColor(state->list, palette.editorBackground);
        ListView_SetTextBkColor(state->list, palette.editorBackground);
        ListView_SetTextColor(state->list, palette.editorText);
        if (HWND header = ListView_GetHeader(state->list)) SetWindowTheme(header, g_app.darkTheme ? L"DarkMode_ItemsView" : nullptr, nullptr);
        const std::pair<const wchar_t*, int> columns[] = {{L"原名称", 330}, {L"新名称", 330}, {L"状态", 120}, {L"所在文件夹", 170}};
        for (int i = 0; i < 4; ++i) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH;
            column.pszText = const_cast<wchar_t*>(columns[i].first);
            column.cx = Scale(columns[i].second);
            ListView_InsertColumn(state->list, i, &column);
        }
        state->undo = child(L"BUTTON", L"撤销上次重命名", WS_TABSTOP, kRnUndo, 16, 588, 150, 30);
        state->apply = child(L"BUTTON", L"执行重命名", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK, 776, 588, 100, 30);
        HWND close = child(L"BUTTON", L"关闭", WS_TABSTOP, IDCANCEL, 884, 588, 92, 30);
        ThemePushButtons({browse, state->undo, state->apply, close});
        EnableWindow(state->undo, !g_lastRename.empty());
        state->populating = true;
        SetWindowTextW(state->folder, g_lastRenameFolder.c_str());
        SetWindowTextW(state->filter, g_lastRenameFilter.c_str());
        SendMessageW(state->subfolders, BM_SETCHECK, g_lastRenameSubfolders ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(state->mode, CB_SETCURSEL, static_cast<WPARAM>(g_lastRenameRule.mode), 0);
        SetWindowTextW(state->a, g_lastRenameRule.a.c_str());
        SetWindowTextW(state->b, g_lastRenameRule.b.c_str());
        SetWindowTextW(state->c, g_lastRenameRule.c.c_str());
        SendMessageW(state->regex, BM_SETCHECK, g_lastRenameRule.regex ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(state->matchCase, BM_SETCHECK, g_lastRenameRule.matchCase ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(state->withExtension, BM_SETCHECK, g_lastRenameRule.withExtension ? BST_CHECKED : BST_UNCHECKED, 0);
        state->populating = false;
        RenameDialogRefresh(*state);
        return 0;
    }
    case WM_NOTIFY: {
        auto* header = reinterpret_cast<NMHDR*>(lParam);
        if (!state || header->hwndFrom != state->list) break;
        if (header->code == LVN_GETDISPINFOW) {
            auto* info = reinterpret_cast<NMLVDISPINFOW*>(lParam);
            if ((info->item.mask & LVIF_TEXT) && info->item.iItem >= 0 && info->item.iItem < static_cast<int>(state->items.size())) {
                const RenameItem& item = state->items[static_cast<size_t>(info->item.iItem)];
                std::wstring text;
                switch (info->item.iSubItem) {
                case 0: text = item.name; break;
                case 1: text = item.change ? item.target : L""; break;
                case 2: text = item.status.empty() ? L"将重命名" : item.status; break;
                default: {
                    const std::wstring root = state->scannedFolder;
                    text = item.folder.size() > root.size() ? item.folder.substr(root.size()) : L".";
                    while (!text.empty() && (text.front() == L'\\' || text.front() == L'/')) text.erase(text.begin());
                    if (text.empty()) text = L".";
                    break;
                }
                }
                wcsncpy_s(info->item.pszText, static_cast<size_t>(info->item.cchTextMax), text.c_str(), _TRUNCATE);
            }
            return 0;
        }
        if (header->code == NM_CUSTOMDRAW) {
            auto* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(lParam);
            if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW;
            if (draw->nmcd.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM)) {
                const size_t index = static_cast<size_t>(draw->nmcd.dwItemSpec);
                const ThemePalette& palette = CurrentPalette();
                draw->clrTextBk = palette.editorBackground;
                draw->clrText = palette.editorText;
                if (index < state->items.size()) {
                    const RenameItem& item = state->items[index];
                    if (item.change && !item.status.empty()) draw->clrText = g_app.darkTheme ? RGB(244, 112, 103) : RGB(190, 30, 30);
                    else if (!item.change) draw->clrText = palette.statusText;
                    else if (draw->iSubItem == 1) draw->clrText = palette.accent;
                }
                return CDRF_NEWFONT;
            }
            return CDRF_DODEFAULT;
        }
        break;
    }
    case WM_TIMER:
        if (wParam == 1) { KillTimer(window, 1); RenameDialogRefresh(*state); return 0; }
        break;
    case WM_COMMAND:
        if (!state) break;
        switch (LOWORD(wParam)) {
        case IDOK: RenameApply(*state); return 0;
        case IDCANCEL: state->done = true; return 0;
        case kRnBrowse: RenameBrowse(*state); return 0;
        case kRnUndo: RenameUndoLast(*state); return 0;
        default: break;
        }
        if (HIWORD(wParam) == CBN_SELCHANGE || HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == BN_CLICKED) SetTimer(window, 1, 200, nullptr);
        return 0;
    case WM_CLOSE:
        if (state) state->done = true;
        return 0;
    case WM_ERASEBKGND: {
        RECT client{};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, g_app.windowBrush);
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        const ThemePalette& palette = CurrentPalette();
        const HWND control = reinterpret_cast<HWND>(lParam);
        const bool box = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX;
        const bool problem = state && control == state->summary && (!state->error.empty() || GetWindowTextValue(control).find(L"有问题") != std::wstring::npos);
        SetTextColor(dc, problem ? (g_app.darkTheme ? RGB(244, 112, 103) : RGB(190, 30, 30)) : state && control == state->summary ? palette.statusText : palette.controlText);
        SetBkColor(dc, box ? palette.controlBackground : palette.windowBackground);
        return reinterpret_cast<LRESULT>(box ? g_app.controlBrush : g_app.windowBrush);
    }
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenBatchRenameDialog() {
    static bool registered = false;
    if (!registered) {
        WNDCLASSW klass{};
        klass.hInstance = g_app.instance;
        klass.lpfnWndProc = Guarded<RenameDialogProc>;
        klass.lpszClassName = L"MCnotepadBatchRename";
        klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        registered = RegisterClassW(&klass) != 0;
    }
    if (g_lastRenameFolder.empty()) {
        if (TabDocument* document = ActiveDocument(); document && !document->path.empty()) g_lastRenameFolder = fs::path(document->path).parent_path().wstring();
    }
    RenameDialogState state;
    RECT owner{};
    GetWindowRect(g_app.window, &owner);
    RECT frame{0, 0, Scale(992), Scale(634)};
    AdjustWindowRectExForDpi(&frame, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME, g_app.dpi);
    const int width = frame.right - frame.left, height = frame.bottom - frame.top;
    HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"MCnotepadBatchRename", L"批量处理：批量重命名文件",
        WS_POPUP | WS_CAPTION | WS_SYSMENU, owner.left + (owner.right - owner.left - width) / 2,
        owner.top + (owner.bottom - owner.top - height) / 2, width, height, g_app.window, nullptr, g_app.instance, &state);
    if (!dialog) return;
    ApplyWindowFrameTheme(dialog);
    EnableWindow(g_app.window, FALSE);
    ShowWindow(dialog, SW_SHOW);
    MSG message{};
    ModalScope modalScope;
    while (!state.done && GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dialog, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    }
    if (message.message == WM_QUIT) PostQuitMessage(static_cast<int>(message.wParam));
    g_lastRenameFolder = GetWindowTextValue(state.folder);
    g_lastRenameFilter = GetWindowTextValue(state.filter);
    g_lastRenameSubfolders = SendMessageW(state.subfolders, BM_GETCHECK, 0, 0) == BST_CHECKED;
    g_lastRenameRule = state.rule;
    EnableWindow(g_app.window, TRUE);
    DestroyWindow(dialog);
    SetForegroundWindow(g_app.window);
    if (TabDocument* document = ActiveDocument()) SetFocus(document->editor);
}
