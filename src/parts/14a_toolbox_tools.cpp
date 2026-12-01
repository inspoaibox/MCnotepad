// ===========================================================================
// More developer toolbox tools (used by 15_developer_toolbox.cpp):
// naming styles, number bases, colours, text statistics, SQL and XML/HTML
// formatting, JSON / YAML / CSV / XML / query-string conversion and types
// generated from JSON. Every tool is a function from input text to output
// text plus a status line; nothing here touches windows.
// ===========================================================================

// ---- Small helpers ------------------------------------------------------------------------

std::vector<std::wstring> ToolLines(std::wstring_view text) {
    std::vector<std::wstring> lines;
    std::wstring line;
    for (size_t i = 0; i < text.size(); ++i) {
        const wchar_t c = text[i];
        if (c == L'\r' || c == L'\n') {
            lines.push_back(line);
            line.clear();
            if (c == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n') ++i;
        } else {
            line += c;
        }
    }
    lines.push_back(line);
    return lines;
}

std::wstring ToolJoin(const std::vector<std::wstring>& lines, std::wstring_view separator = L"\r\n") {
    std::wstring out;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i) out += separator;
        out += lines[i];
    }
    return out;
}

std::wstring ToolTrim(std::wstring_view text) {
    size_t first = 0, last = text.size();
    while (first < last && (iswspace(text[first]) || text[first] == 0x3000 || text[first] == 0xFEFF)) ++first;
    while (last > first && (iswspace(text[last - 1]) || text[last - 1] == 0x3000)) --last;
    return std::wstring(text.substr(first, last - first));
}

std::wstring ToolLower(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(towlower(c));
    return text;
}

std::wstring ToolUpper(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(towupper(c));
    return text;
}

bool ToolIsAsciiAlnum(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9');
}

// "label" padded with spaces to `width` columns (CJK characters are two columns wide).
std::wstring PadLabel(const std::wstring& label, int width) {
    int columns = 0;
    for (const wchar_t c : label) columns += (c >= 0x1100 && (c <= 0x115F || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3) ||
        (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60) || (c >= 0xFFE0 && c <= 0xFFE6))) ? 2 : 1;
    return label + std::wstring(static_cast<size_t>(std::max(1, width - columns)), L' ');
}

// ---- Naming styles ------------------------------------------------------------------------

// "HTTPServerError_code-2" -> http server error code 2
std::vector<std::wstring> SplitIdentifierWords(std::wstring_view text) {
    std::vector<std::wstring> words;
    std::wstring word;
    const auto flush = [&] { if (!word.empty()) { words.push_back(ToolLower(word)); word.clear(); } };
    for (size_t i = 0; i < text.size(); ++i) {
        const wchar_t c = text[i];
        if (!iswalnum(c)) { flush(); continue; }
        if (!word.empty()) {
            const wchar_t previous = word.back();
            const bool upper = iswupper(c) != 0;
            const bool nextLower = i + 1 < text.size() && iswlower(text[i + 1]);
            if (upper && (iswlower(previous) || iswdigit(previous))) flush();               // fooBar, v2Api
            else if (upper && iswupper(previous) && nextLower) flush();                     // HTTPServer
        }
        word += c;
    }
    flush();
    return words;
}

std::wstring Capitalized(std::wstring word) {
    if (!word.empty()) word[0] = static_cast<wchar_t>(towupper(word[0]));
    return word;
}

enum NamingStyle { kNameCamel, kNamePascal, kNameSnake, kNameKebab, kNameConstant, kNameDot, kNameTitle, kNameSpaced, kNameStyleCount };
const wchar_t* const kNamingStyleNames[kNameStyleCount] = {
    L"camelCase", L"PascalCase", L"snake_case", L"kebab-case", L"CONSTANT_CASE", L"dot.case", L"Title Case", L"空格分隔"};

std::wstring ApplyNamingStyle(const std::vector<std::wstring>& words, int style) {
    std::wstring out;
    for (size_t i = 0; i < words.size(); ++i) {
        const std::wstring& word = words[i];
        switch (style) {
        case kNameCamel: out += i == 0 ? word : Capitalized(word); break;
        case kNamePascal: out += Capitalized(word); break;
        case kNameSnake: out += (i ? L"_" : L"") + word; break;
        case kNameKebab: out += (i ? L"-" : L"") + word; break;
        case kNameConstant: out += (i ? L"_" : L"") + ToolUpper(word); break;
        case kNameDot: out += (i ? L"." : L"") + word; break;
        case kNameTitle: out += (i ? L" " : L"") + Capitalized(word); break;
        default: out += (i ? L" " : L"") + word; break;
        }
    }
    return out;
}

// action 0: every style for the first line; 1..: that style for every line (indentation kept).
void RunNamingTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    const std::vector<std::wstring> lines = ToolLines(input);
    if (ToolTrim(input).empty()) {
        status = L"输入标识符，如 user_name、userName、user-name，多行逐行转换";
        return;
    }
    if (action <= 0) {
        std::wstring first;
        for (const std::wstring& line : lines) if (!ToolTrim(line).empty()) { first = ToolTrim(line); break; }
        const std::vector<std::wstring> words = SplitIdentifierWords(first);
        for (int style = 0; style < kNameStyleCount; ++style) {
            output += (style ? L"\r\n" : L"") + PadLabel(kNamingStyleNames[style], 16) + ApplyNamingStyle(words, style);
        }
        status = lines.size() > 1 ? L"多行输入时只显示第一行；选择具体格式可逐行转换" : L"拆分为 " + std::to_wstring(words.size()) + L" 个单词";
        return;
    }
    std::vector<std::wstring> converted;
    for (const std::wstring& line : lines) {
        size_t indent = 0;
        while (indent < line.size() && (line[indent] == L' ' || line[indent] == L'\t')) ++indent;
        const std::wstring body = ToolTrim(line);
        converted.push_back(body.empty() ? line : line.substr(0, indent) + ApplyNamingStyle(SplitIdentifierWords(body), action - 1));
    }
    output = ToolJoin(converted);
    status = L"已转换 " + std::to_wstring(lines.size()) + L" 行";
}

// ---- Number bases ------------------------------------------------------------------------

// Unsigned big integer, base 2^32, little-endian.
struct BigNumber {
    std::vector<uint32_t> limbs;
    bool Zero() const { return limbs.empty(); }
    void Trim() { while (!limbs.empty() && limbs.back() == 0) limbs.pop_back(); }
    void MultiplyAdd(uint32_t factor, uint32_t add) {
        uint64_t carry = add;
        for (uint32_t& limb : limbs) {
            const uint64_t value = static_cast<uint64_t>(limb) * factor + carry;
            limb = static_cast<uint32_t>(value);
            carry = value >> 32;
        }
        if (carry) limbs.push_back(static_cast<uint32_t>(carry));
    }
    uint32_t Divide(uint32_t divisor) {
        uint64_t remainder = 0;
        for (size_t i = limbs.size(); i-- > 0;) {
            const uint64_t value = (remainder << 32) | limbs[i];
            limbs[i] = static_cast<uint32_t>(value / divisor);
            remainder = value % divisor;
        }
        Trim();
        return static_cast<uint32_t>(remainder);
    }
    std::wstring ToString(uint32_t base) const {
        if (Zero()) return L"0";
        BigNumber copy = *this;
        std::wstring digits;
        while (!copy.Zero()) digits += L"0123456789ABCDEF"[copy.Divide(base)];
        std::reverse(digits.begin(), digits.end());
        return digits;
    }
    size_t Bits() const {
        if (Zero()) return 0;
        size_t bits = (limbs.size() - 1) * 32;
        for (uint32_t top = limbs.back(); top; top >>= 1) ++bits;
        return bits;
    }
    bool FitsU64() const { return limbs.size() <= 2; }
    uint64_t U64() const {
        return (limbs.size() > 0 ? limbs[0] : 0) | (limbs.size() > 1 ? static_cast<uint64_t>(limbs[1]) << 32 : 0);
    }
    static BigNumber From(uint64_t value) {
        BigNumber number;
        number.limbs = {static_cast<uint32_t>(value), static_cast<uint32_t>(value >> 32)};
        number.Trim();
        return number;
    }
};

int DigitValue(wchar_t c) {
    if (c >= L'0' && c <= L'9') return c - L'0';
    if (c >= L'a' && c <= L'z') return c - L'a' + 10;
    if (c >= L'A' && c <= L'Z') return c - L'A' + 10;
    return 99;
}

// "0xFF", "0b1010", "0o17", "FFh", "-12"; base 0 = decide (hex letters -> 16).
bool ParseBigNumber(std::wstring text, int base, BigNumber& number, bool& negative, int& usedBase, std::wstring& error) {
    text.erase(std::remove_if(text.begin(), text.end(), [](wchar_t c) { return c == L'_' || c == L',' || c == L' ' || c == L'\''; }), text.end());
    negative = !text.empty() && text[0] == L'-';
    if (negative || (!text.empty() && text[0] == L'+')) text.erase(0, 1);
    const std::wstring lower = ToolLower(text);
    usedBase = base;
    if (lower.rfind(L"0x", 0) == 0) { usedBase = 16; text.erase(0, 2); }
    else if (lower.rfind(L"0b", 0) == 0 && base != 16) { usedBase = 2; text.erase(0, 2); }
    else if (lower.rfind(L"0o", 0) == 0) { usedBase = 8; text.erase(0, 2); }
    else if (!lower.empty() && lower.back() == L'h' && base != 10) { usedBase = 16; text.pop_back(); }
    else if (lower.rfind(L"#", 0) == 0) { usedBase = 16; text.erase(0, 1); }
    if (usedBase == 0) {
        usedBase = 10;
        for (const wchar_t c : text) if (DigitValue(c) >= 10 && DigitValue(c) < 16) usedBase = 16;
    }
    if (text.empty()) { error = L"没有数字"; return false; }
    number = BigNumber{};
    for (const wchar_t c : text) {
        const int digit = DigitValue(c);
        if (digit >= usedBase) {
            error = L"“" + std::wstring(1, c) + L"”不是 " + std::to_wstring(usedBase) + L" 进制的数字";
            return false;
        }
        number.MultiplyAdd(static_cast<uint32_t>(usedBase), static_cast<uint32_t>(digit));
    }
    number.Trim();
    return true;
}

std::wstring GroupDigits(const std::wstring& digits, size_t group, wchar_t separator) {
    std::wstring out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % group == 0) out += separator;
        out += digits[i];
    }
    return out;
}

// action: 0 auto, 1 decimal, 2 hex, 3 binary, 4 octal (base of unprefixed input).
void RunRadixTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    static const int bases[] = {0, 10, 16, 2, 8};
    const int base = bases[std::clamp(action, 0, 4)];
    const std::wstring text = ToolTrim(input);
    if (text.empty()) {
        status = L"输入数字，如 255、0xFF、0b1010；也可以计算 0xFF & 0x0F、1 << 10";
        return;
    }
    // A binary operation between two numbers (64-bit, unsigned)?
    static const wchar_t* const operators[] = {L"<<", L">>", L"&", L"|", L"^", L"+", L"*", L"/", L"%", L" - "};
    for (const wchar_t* op : operators) {
        const size_t at = text.find(op, 1);
        if (at == std::wstring::npos) continue;
        BigNumber left, right;
        bool leftNegative = false, rightNegative = false;
        int usedLeft = 0, usedRight = 0;
        std::wstring error;
        if (!ParseBigNumber(text.substr(0, at), base, left, leftNegative, usedLeft, error) ||
            !ParseBigNumber(text.substr(at + wcslen(op)), base, right, rightNegative, usedRight, error)) {
            status = error;
            return;
        }
        if (!left.FitsU64() || !right.FitsU64()) { status = L"运算只支持 64 位以内的数"; return; }
        const uint64_t a = leftNegative ? 0 - left.U64() : left.U64(), b = rightNegative ? 0 - right.U64() : right.U64();
        const std::wstring o = ToolTrim(op);
        uint64_t result = 0;
        if (o == L"<<") result = b >= 64 ? 0 : a << b;
        else if (o == L">>") result = b >= 64 ? 0 : a >> b;
        else if (o == L"&") result = a & b;
        else if (o == L"|") result = a | b;
        else if (o == L"^") result = a ^ b;
        else if (o == L"+") result = a + b;
        else if (o == L"-") result = a - b;
        else if (o == L"*") result = a * b;
        else if (o == L"/" || o == L"%") {
            if (b == 0) { status = L"除数不能为 0"; return; }
            result = o == L"/" ? a / b : a % b;
        }
        RunRadixTool(L"0x" + BigNumber::From(result).ToString(16), 0, output, status);
        status = L"按 64 位无符号整数计算：" + text;
        return;
    }
    if (!text.empty() && text[0] == L'~') {
        BigNumber value;
        bool negative = false;
        int used = 0;
        std::wstring error;
        if (!ParseBigNumber(text.substr(1), base, value, negative, used, error) || !value.FitsU64()) { status = error.empty() ? L"只支持 64 位以内的数" : error; return; }
        RunRadixTool(L"0x" + BigNumber::From(~(negative ? 0 - value.U64() : value.U64())).ToString(16), 0, output, status);
        status = L"按 64 位取反";
        return;
    }
    BigNumber value;
    bool negative = false;
    int used = 0;
    std::wstring error;
    if (!ParseBigNumber(text, base, value, negative, used, error)) { status = error; return; }
    const std::wstring sign = negative && !value.Zero() ? L"-" : L"";
    std::vector<std::pair<std::wstring, std::wstring>> rows = {
        {L"十进制", sign + GroupDigits(value.ToString(10), 3, L',')},
        {L"十六进制", sign + L"0x" + value.ToString(16)},
        {L"八进制", sign + L"0o" + value.ToString(8)},
        {L"二进制", sign + L"0b" + GroupDigits(value.ToString(2), 4, L' ')},
        {L"位数", std::to_wstring(value.Bits()) + L" 位"},
    };
    if (value.FitsU64()) {
        const uint64_t raw = negative ? 0 - value.U64() : value.U64();
        wchar_t buffer[64]{};
        swprintf_s(buffer, L"%lld（0x%016llX）", static_cast<long long>(raw), static_cast<unsigned long long>(raw));
        rows.emplace_back(L"有符号 64 位", buffer);
        swprintf_s(buffer, L"%llu", static_cast<unsigned long long>(raw));
        rows.emplace_back(L"无符号 64 位", buffer);
        if (raw <= 0xFFFFFFFFull || (negative && value.U64() <= 0x80000000ull)) {
            const uint32_t low = static_cast<uint32_t>(raw);
            swprintf_s(buffer, L"%d（0x%08X）", static_cast<int>(low), low);
            rows.emplace_back(L"有符号 32 位", buffer);
        }
        if (!negative && raw >= 0x20 && raw <= 0x10FFFF && (raw < 0xD800 || raw > 0xDFFF) && raw != 0x7F) {
            std::wstring character;
            if (raw > 0xFFFF) {
                const uint64_t v = raw - 0x10000;
                character += static_cast<wchar_t>(0xD800 + (v >> 10));
                character += static_cast<wchar_t>(0xDC00 + (v & 0x3FF));
            } else {
                character += static_cast<wchar_t>(raw);
            }
            swprintf_s(buffer, L"U+%04llX", static_cast<unsigned long long>(raw));
            rows.emplace_back(L"字符", character + L"（" + buffer + L"）");
        }
    }
    for (const auto& [label, value_] : rows) output += (output.empty() ? L"" : L"\r\n") + PadLabel(label, 14) + value_;
    status = L"按 " + std::to_wstring(used) + L" 进制识别输入";
}

// ---- Colours -----------------------------------------------------------------------------

int g_toolColor = -1;  // the colour tool's result (COLORREF), -1 = none; drawn as a swatch

void RgbToHsl(double r, double g, double b, double& h, double& s, double& l) {
    const double maxv = std::max({r, g, b}), minv = std::min({r, g, b});
    l = (maxv + minv) / 2;
    if (maxv == minv) { h = s = 0; return; }
    const double d = maxv - minv;
    s = l > 0.5 ? d / (2 - maxv - minv) : d / (maxv + minv);
    if (maxv == r) h = (g - b) / d + (g < b ? 6 : 0);
    else if (maxv == g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    h *= 60;
}

double HueToChannel(double p, double q, double t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0 / 6) return p + (q - p) * 6 * t;
    if (t < 1.0 / 2) return q;
    if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
    return p;
}

void HslToRgb(double h, double s, double l, double& r, double& g, double& b) {
    h = std::fmod(std::fmod(h, 360) + 360, 360) / 360;
    if (s == 0) { r = g = b = l; return; }
    const double q = l < 0.5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
    r = HueToChannel(p, q, h + 1.0 / 3);
    g = HueToChannel(p, q, h);
    b = HueToChannel(p, q, h - 1.0 / 3);
}

// Numbers in "rgb(1, 2, 3)" / "hsl(210 50% 40% / .5)" / "1,2,3".
std::vector<double> ColorNumbers(std::wstring_view text, std::vector<bool>* percent = nullptr) {
    std::vector<double> numbers;
    for (size_t i = 0; i < text.size();) {
        if (iswdigit(text[i]) || (text[i] == L'.' && i + 1 < text.size() && iswdigit(text[i + 1])) ||
            (text[i] == L'-' && i + 1 < text.size() && (iswdigit(text[i + 1]) || text[i + 1] == L'.'))) {
            size_t end = i + 1;
            while (end < text.size() && (iswdigit(text[end]) || text[end] == L'.')) ++end;
            numbers.push_back(_wtof(std::wstring(text.substr(i, end - i)).c_str()));
            if (percent) percent->push_back(end < text.size() && text[end] == L'%');
            i = end;
        } else {
            ++i;
        }
    }
    return numbers;
}

void RunColorTool(const std::wstring& input, std::wstring& output, std::wstring& status) {
    g_toolColor = -1;
    std::wstring text = ToolLower(ToolTrim(input));
    if (text.empty()) {
        status = L"输入颜色，如 #3B82F6、#38f、rgb(59,130,246)、rgba(…)、hsl(217,91%,60%)、0xFF3B82F6";
        return;
    }
    double r = 0, g = 0, b = 0, a = 1;
    bool ok = false;
    std::wstring hex;
    if (text[0] == L'#') hex = text.substr(1);
    else if (text.rfind(L"0x", 0) == 0) hex = text.substr(2);
    else if (std::all_of(text.begin(), text.end(), [](wchar_t c) { return iswxdigit(c); }) && (text.size() == 6 || text.size() == 8 || text.size() == 3)) hex = text;
    if (!hex.empty() || text[0] == L'#') {
        if (!std::all_of(hex.begin(), hex.end(), [](wchar_t c) { return iswxdigit(c); })) { status = L"十六进制颜色里有无效字符"; return; }
        const auto byte = [&](size_t at) { return static_cast<double>(DigitValue(hex[at]) * 16 + DigitValue(hex[at + 1])); };
        const bool argb = text.rfind(L"0x", 0) == 0 && hex.size() == 8;  // 0xAARRGGBB (Android / .NET)
        if (hex.size() == 3 || hex.size() == 4) {
            r = DigitValue(hex[0]) * 17.0; g = DigitValue(hex[1]) * 17.0; b = DigitValue(hex[2]) * 17.0;
            if (hex.size() == 4) a = DigitValue(hex[3]) * 17.0 / 255;
            ok = true;
        } else if (hex.size() == 6) {
            r = byte(0); g = byte(2); b = byte(4);
            ok = true;
        } else if (hex.size() == 8) {
            if (argb) { a = byte(0) / 255; r = byte(2); g = byte(4); b = byte(6); }
            else { r = byte(0); g = byte(2); b = byte(4); a = byte(6) / 255; }
            ok = true;
        }
    } else {
        std::vector<bool> percent;
        const std::vector<double> n = ColorNumbers(text, &percent);
        if (text.rfind(L"hsl", 0) == 0 && n.size() >= 3) {
            HslToRgb(n[0], n[1] / 100, n[2] / 100, r, g, b);
            r *= 255; g *= 255; b *= 255;
            if (n.size() >= 4) a = percent[3] ? n[3] / 100 : n[3];
            ok = true;
        } else if ((text.rfind(L"hsv", 0) == 0 || text.rfind(L"hsb", 0) == 0) && n.size() >= 3) {
            const double s = n[1] / 100, v = n[2] / 100, l = v * (1 - s / 2);
            const double sl = (l == 0 || l == 1) ? 0 : (v - l) / std::min(l, 1 - l);
            HslToRgb(n[0], sl, l, r, g, b);
            r *= 255; g *= 255; b *= 255;
            ok = true;
        } else if (n.size() >= 3) {  // rgb(), rgba() or bare "r, g, b"
            const auto channel = [&](size_t i) { return percent[i] ? n[i] * 2.55 : n[i]; };
            r = channel(0); g = channel(1); b = channel(2);
            if (n.size() >= 4) a = percent[3] ? n[3] / 100 : n[3] > 1 ? n[3] / 255 : n[3];
            ok = true;
        } else if (n.size() == 1 && text.find_first_not_of(L"0123456789") == std::wstring::npos) {
            const uint32_t value = static_cast<uint32_t>(_wtoi64(text.c_str()));
            r = (value >> 16) & 0xFF; g = (value >> 8) & 0xFF; b = value & 0xFF;
            ok = true;
        }
    }
    if (!ok) { status = L"无法识别的颜色格式"; return; }
    const int R = std::clamp(static_cast<int>(std::lround(r)), 0, 255), G = std::clamp(static_cast<int>(std::lround(g)), 0, 255),
              B = std::clamp(static_cast<int>(std::lround(b)), 0, 255);
    a = std::clamp(a, 0.0, 1.0);
    const int A = static_cast<int>(std::lround(a * 255));
    double h = 0, s = 0, l = 0;
    RgbToHsl(R / 255.0, G / 255.0, B / 255.0, h, s, l);
    const double maxv = std::max({R, G, B}) / 255.0, minv = std::min({R, G, B}) / 255.0;
    const double hsvS = maxv == 0 ? 0 : (maxv - minv) / maxv;
    const double k = 1 - maxv;
    const auto cmyk = [&](int channel) { return k >= 1 ? 0.0 : (1 - channel / 255.0 - k) / (1 - k) * 100; };
    wchar_t line[160]{};
    const auto add = [&](const wchar_t* label) { output += (output.empty() ? L"" : L"\r\n") + PadLabel(label, 11) + line; };
    swprintf_s(line, L"#%02X%02X%02X", R, G, B); add(L"HEX");
    if (A < 255) { swprintf_s(line, L"#%02X%02X%02X%02X", R, G, B, A); add(L"HEX+透明"); }
    swprintf_s(line, L"rgb(%d, %d, %d)", R, G, B); add(L"RGB");
    swprintf_s(line, L"rgba(%d, %d, %d, %.2g)", R, G, B, a); add(L"RGBA");
    swprintf_s(line, L"hsl(%.0f, %.0f%%, %.0f%%)", h, s * 100, l * 100); add(L"HSL");
    swprintf_s(line, L"hsv(%.0f, %.0f%%, %.0f%%)", h, hsvS * 100, maxv * 100); add(L"HSV/HSB");
    swprintf_s(line, L"cmyk(%.0f%%, %.0f%%, %.0f%%, %.0f%%)", cmyk(R), cmyk(G), cmyk(B), k * 100); add(L"CMYK");
    swprintf_s(line, L"0x%02X%02X%02X%02X", A, R, G, B); add(L"ARGB");
    swprintf_s(line, L"RGB(%d, %d, %d) = 0x00%02X%02X%02X", R, G, B, B, G, R); add(L"COLORREF");
    swprintf_s(line, L"%d", (R << 16) | (G << 8) | B); add(L"十进制");
    swprintf_s(line, L"%.4g, %.4g, %.4g", R / 255.0, G / 255.0, B / 255.0); add(L"0-1 浮点");
    g_toolColor = static_cast<int>(RGB(R, G, B));
    const double luminance = 0.2126 * R + 0.7152 * G + 0.0722 * B;
    status = luminance > 150 ? L"浅色：上面的文字建议用深色" : L"深色：上面的文字建议用白色";
}

// ---- Text statistics ---------------------------------------------------------------------

bool IsCjkIdeograph(uint32_t c) {
    return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x20000 && c <= 0x2EBEF) ||
           (c >= 0xF900 && c <= 0xFAFF) || (c >= 0x30000 && c <= 0x3134F);
}

void RunTextStatsTool(const std::wstring& input, std::wstring& output, std::wstring& status) {
    size_t characters = 0, cjk = 0, letters = 0, digits = 0, spaces = 0, punctuation = 0, englishWords = 0;
    size_t lines = 1, blankLines = 0;
    bool inWord = false, lineHasText = false;
    for (size_t i = 0; i < input.size(); ++i) {
        uint32_t c = input[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < input.size()) {
            c = 0x10000 + ((c - 0xD800) << 10) + (input[i + 1] - 0xDC00);
            ++i;
        }
        if (c == L'\r' || c == L'\n') {
            if (c == L'\r' && i + 1 < input.size() && input[i + 1] == L'\n') ++i;
            if (!lineHasText) ++blankLines;
            ++lines;
            lineHasText = false;
            inWord = false;
            continue;
        }
        ++characters;
        const bool isLetter = c < 0x10000 && (ToolIsAsciiAlnum(static_cast<wchar_t>(c)) && !iswdigit(static_cast<wchar_t>(c)));
        if (IsCjkIdeograph(c)) ++cjk;
        else if (c < 0x80 && iswdigit(static_cast<wchar_t>(c))) ++digits;
        else if (isLetter) ++letters;
        else if (c == L' ' || c == L'\t' || c == 0x3000) ++spaces;
        else if (c < 0x10000 && iswpunct(static_cast<wchar_t>(c))) ++punctuation;
        else if ((c >= 0x3000 && c <= 0x303F) || (c >= 0xFF00 && c <= 0xFFEF)) ++punctuation;
        if (c != L' ' && c != L'\t' && c != 0x3000) lineHasText = true;
        const bool wordChar = c < 0x80 && (ToolIsAsciiAlnum(static_cast<wchar_t>(c)) || c == L'\'' || c == L'_');
        if (wordChar && !inWord) ++englishWords;
        inWord = wordChar;
    }
    if (!lineHasText) ++blankLines;
    if (input.empty()) { lines = 0; blankLines = 0; }
    const std::string utf8 = WideToUtf8(input);
    const int gbk = input.empty() ? 0 : WideCharToMultiByte(936, 0, input.data(), static_cast<int>(input.size()), nullptr, 0, nullptr, nullptr);
    const auto row = [&](const wchar_t* label, size_t value, const wchar_t* note = L"") {
        output += (output.empty() ? L"" : L"\r\n") + PadLabel(label, 20) + std::to_wstring(value) + note;
    };
    row(L"字符数", characters, L"（不含换行）");
    row(L"字符数（不含空白）", characters - spaces);
    row(L"中文字数", cjk);
    row(L"英文单词", englishWords);
    row(L"字母", letters);
    row(L"数字", digits);
    row(L"标点符号", punctuation);
    row(L"空格", spaces);
    row(L"行数", lines);
    row(L"空行", blankLines);
    row(L"UTF-8 字节", utf8.size());
    row(L"GBK 字节", static_cast<size_t>(std::max(0, gbk)));
    row(L"UTF-16 单元", input.size(), L"（JavaScript 的 length）");
    const size_t minutes = (cjk / 400) + (englishWords / 200);
    status = L"约需阅读 " + std::to_wstring(std::max<size_t>(1, minutes)) + L" 分钟（中文 400 字 / 分钟）";
}

// ---- SQL ---------------------------------------------------------------------------------

struct SqlToken {
    enum Kind { Word, Number, String, Comment, Symbol } kind;
    std::wstring text;
    bool lineComment = false;
};

std::vector<SqlToken> SqlTokens(const std::wstring& sql) {
    std::vector<SqlToken> tokens;
    for (size_t i = 0; i < sql.size();) {
        const wchar_t c = sql[i];
        if (iswspace(c)) { ++i; continue; }
        if (c == L'-' && i + 1 < sql.size() && sql[i + 1] == L'-') {
            size_t end = sql.find_first_of(L"\r\n", i);
            if (end == std::wstring::npos) end = sql.size();
            tokens.push_back({SqlToken::Comment, sql.substr(i, end - i), true});
            i = end;
        } else if (c == L'#' ) {
            size_t end = sql.find_first_of(L"\r\n", i);
            if (end == std::wstring::npos) end = sql.size();
            tokens.push_back({SqlToken::Comment, sql.substr(i, end - i), true});
            i = end;
        } else if (c == L'/' && i + 1 < sql.size() && sql[i + 1] == L'*') {
            size_t end = sql.find(L"*/", i + 2);
            end = end == std::wstring::npos ? sql.size() : end + 2;
            tokens.push_back({SqlToken::Comment, sql.substr(i, end - i)});
            i = end;
        } else if (c == L'\'' || c == L'"' || c == L'`' || c == L'[') {
            const wchar_t close = c == L'[' ? L']' : c;
            size_t end = i + 1;
            while (end < sql.size()) {
                if (sql[end] == close) {
                    if (close != L']' && end + 1 < sql.size() && sql[end + 1] == close) { end += 2; continue; }  // '' escape
                    ++end;
                    break;
                }
                if (sql[end] == L'\\' && close == L'\'') ++end;
                ++end;
            }
            tokens.push_back({SqlToken::String, sql.substr(i, std::min(end, sql.size()) - i)});
            i = std::min(end, sql.size());
        } else if (iswdigit(c) || (c == L'.' && i + 1 < sql.size() && iswdigit(sql[i + 1]))) {
            size_t end = i + 1;
            while (end < sql.size() && (iswalnum(sql[end]) || sql[end] == L'.')) ++end;
            tokens.push_back({SqlToken::Number, sql.substr(i, end - i)});
            i = end;
        } else if (iswalpha(c) || c == L'_' || c == L'@' || c == L'$' || c > 0x7F) {
            size_t end = i + 1;
            while (end < sql.size() && (iswalnum(sql[end]) || sql[end] == L'_' || sql[end] == L'$' || sql[end] == L'@' || sql[end] > 0x7F) && !iswspace(sql[end])) ++end;
            tokens.push_back({SqlToken::Word, sql.substr(i, end - i)});
            i = end;
        } else {
            static const wchar_t* const pairs[] = {L"<=", L">=", L"<>", L"!=", L"::", L"||", L":=", L"->>", L"->"};
            size_t length = 1;
            for (const wchar_t* pair : pairs) if (sql.compare(i, wcslen(pair), pair) == 0) { length = wcslen(pair); break; }
            tokens.push_back({SqlToken::Symbol, sql.substr(i, length)});
            i += length;
        }
    }
    return tokens;
}

bool IsSqlKeyword(const std::wstring& upper) {
    static const std::unordered_set<std::wstring> keywords = {
        L"SELECT", L"FROM", L"WHERE", L"AND", L"OR", L"NOT", L"IN", L"IS", L"NULL", L"LIKE", L"ILIKE", L"BETWEEN", L"EXISTS", L"AS",
        L"ON", L"JOIN", L"LEFT", L"RIGHT", L"INNER", L"OUTER", L"FULL", L"CROSS", L"NATURAL", L"GROUP", L"ORDER", L"BY", L"HAVING",
        L"LIMIT", L"OFFSET", L"UNION", L"ALL", L"DISTINCT", L"INSERT", L"INTO", L"VALUES", L"UPDATE", L"SET", L"DELETE", L"CREATE",
        L"TABLE", L"VIEW", L"INDEX", L"DROP", L"ALTER", L"ADD", L"COLUMN", L"PRIMARY", L"KEY", L"FOREIGN", L"REFERENCES", L"DEFAULT",
        L"CASE", L"WHEN", L"THEN", L"ELSE", L"END", L"ASC", L"DESC", L"WITH", L"RECURSIVE", L"RETURNING", L"INTERSECT", L"EXCEPT",
        L"TRUE", L"FALSE", L"COUNT", L"SUM", L"AVG", L"MIN", L"MAX", L"COALESCE", L"CAST", L"IF", L"REPLACE", L"UNIQUE", L"CONSTRAINT",
        L"WINDOW", L"OVER", L"PARTITION", L"ROWS", L"RANGE", L"FETCH", L"NEXT", L"ONLY", L"TOP", L"USING", L"LATERAL", L"CONFLICT",
        L"DO", L"NOTHING", L"DUPLICATE", L"TRUNCATE", L"BEGIN", L"COMMIT", L"ROLLBACK", L"INT", L"INTEGER", L"VARCHAR", L"TEXT",
        L"BIGINT", L"DECIMAL", L"DATETIME", L"TIMESTAMP", L"DATE", L"BOOLEAN", L"AUTO_INCREMENT", L"ENGINE", L"CHARSET", L"COMMENT"};
    return keywords.count(upper) != 0;
}

// Formats (pretty) or compresses SQL. Keywords are upper-cased in both.
std::wstring FormatSql(const std::wstring& sql, bool pretty) {
    const std::vector<SqlToken> tokens = SqlTokens(sql);
    static const std::unordered_set<std::wstring> clauses = {
        L"SELECT", L"FROM", L"WHERE", L"GROUP BY", L"ORDER BY", L"HAVING", L"LIMIT", L"OFFSET", L"UNION", L"UNION ALL", L"INTERSECT",
        L"EXCEPT", L"VALUES", L"SET", L"INSERT INTO", L"UPDATE", L"DELETE FROM", L"RETURNING", L"WITH", L"WINDOW", L"ON CONFLICT",
        L"ON DUPLICATE KEY UPDATE", L"PARTITION BY"};
    static const std::unordered_set<std::wstring> joins = {
        L"JOIN", L"INNER JOIN", L"LEFT JOIN", L"RIGHT JOIN", L"FULL JOIN", L"CROSS JOIN", L"LEFT OUTER JOIN", L"RIGHT OUTER JOIN",
        L"FULL OUTER JOIN", L"NATURAL JOIN"};
    std::wstring out;
    const std::wstring unit = L"  ";
    int base = 0;           // indent of the current statement level
    bool listBreaks = false;  // commas start new lines (select list, group/order by, set)
    bool logicBreaks = false; // AND / OR start new lines (where, having, on)
    int logicLevel = 1;       // their indent below `base` (2 under a JOIN)
    struct Paren { bool subquery; int base; bool listBreaks; bool logicBreaks; };
    std::vector<Paren> parens;
    bool needSpace = false;
    const auto newline = [&](int level) {
        while (!out.empty() && out.back() == L' ') out.pop_back();
        if (!out.empty()) out += L"\r\n";
        for (int i = 0; i < level; ++i) out += unit;
        needSpace = false;
    };
    const auto word = [&](const std::wstring& text) {
        if (needSpace) out += L' ';
        out += text;
        needSpace = true;
    };
    for (size_t i = 0; i < tokens.size(); ++i) {
        const SqlToken& token = tokens[i];
        if (token.kind == SqlToken::Comment) {
            if (!pretty) continue;
            if (token.lineComment) { word(token.text); newline(base + 1); }
            else word(token.text);
            continue;
        }
        if (token.kind == SqlToken::Word) {
            // Multi-word keywords: GROUP BY, LEFT OUTER JOIN, INSERT INTO ...
            std::wstring upper = ToolUpper(token.text);
            size_t last = i;
            std::wstring phrase = upper;
            for (size_t j = i + 1; j < tokens.size() && j <= i + 3 && tokens[j].kind == SqlToken::Word; ++j) {
                const std::wstring candidate = phrase + L" " + ToolUpper(tokens[j].text);
                bool prefix = false;
                for (const auto* set : {&clauses, &joins}) for (const std::wstring& known : *set) if (known.rfind(candidate, 0) == 0) prefix = true;
                if (!prefix) break;
                phrase = candidate;
                last = j;
            }
            const bool isClause = clauses.count(phrase) != 0, isJoin = joins.count(phrase) != 0;
            const bool inFunction = !parens.empty() && !parens.back().subquery;
            if ((isClause || isJoin) && inFunction) {
                word(phrase);
                i = last;
                continue;
            }
            if (isClause || isJoin) {
                if (pretty) {
                    if (isJoin) {
                        newline(base + 1);
                        word(phrase);
                    } else {
                        const bool inline_ = phrase == L"LIMIT" || phrase == L"OFFSET" || phrase == L"UNION" || phrase == L"UNION ALL" ||
                                             phrase == L"INTERSECT" || phrase == L"EXCEPT" || phrase == L"PARTITION BY";
                        if (phrase == L"PARTITION BY") { word(phrase); }
                        else {
                            newline(base);
                            word(phrase);
                            if (phrase == L"UNION" || phrase == L"UNION ALL" || phrase == L"INTERSECT" || phrase == L"EXCEPT") newline(base);
                            else if (!inline_) newline(base + 1);
                        }
                    }
                    listBreaks = phrase == L"SELECT" || phrase == L"GROUP BY" || phrase == L"ORDER BY" || phrase == L"SET" ||
                                 phrase == L"ON DUPLICATE KEY UPDATE";
                    logicBreaks = phrase == L"WHERE" || phrase == L"HAVING" || isJoin;
                    logicLevel = isJoin ? 2 : 1;
                } else {
                    word(phrase);
                }
                i = last;
                continue;
            }
            if (pretty && logicBreaks && (upper == L"AND" || upper == L"OR")) {
                // BETWEEN x AND y stays on its line.
                bool between = false;
                for (size_t back = i; back-- > 0 && back + 4 > i;) if (ToolUpper(tokens[back].text) == L"BETWEEN") between = true;
                if (!between) { newline(base + logicLevel); word(upper); continue; }
            }
            word(IsSqlKeyword(upper) ? upper : token.text);
            continue;
        }
        if (token.kind != SqlToken::Symbol) { word(token.text); continue; }
        const std::wstring& s = token.text;
        if (s == L",") {
            out += L',';
            if (pretty && listBreaks && (parens.empty() || parens.back().subquery)) newline(base + 1);
            else needSpace = true;
        } else if (s == L"(") {
            const bool subquery = i + 1 < tokens.size() && tokens[i + 1].kind == SqlToken::Word &&
                (ToolUpper(tokens[i + 1].text) == L"SELECT" || ToolUpper(tokens[i + 1].text) == L"WITH");
            static const std::unordered_set<std::wstring> functions = {L"COUNT", L"SUM", L"AVG", L"MIN", L"MAX", L"COALESCE", L"CAST", L"IF",
                L"REPLACE", L"DATE", L"TIMESTAMP", L"DECIMAL", L"VARCHAR", L"LEFT", L"RIGHT", L"OVER", L"VALUES"};
            const bool function = !out.empty() && needSpace && i > 0 && tokens[i - 1].kind == SqlToken::Word &&
                (!IsSqlKeyword(ToolUpper(tokens[i - 1].text)) || functions.count(ToolUpper(tokens[i - 1].text)) != 0) &&
                ToolUpper(tokens[i - 1].text) != L"VALUES";
            if (needSpace && !function) out += L' ';
            out += L'(';
            needSpace = false;
            parens.push_back({subquery, base, listBreaks, logicBreaks});
            if (subquery) base += 2;
        } else if (s == L")") {
            Paren open = parens.empty() ? Paren{false, base, listBreaks, logicBreaks} : parens.back();
            if (!parens.empty()) parens.pop_back();
            if (open.subquery) {
                base = open.base;
                if (pretty) newline(base + 1);
            }
            listBreaks = open.listBreaks;
            logicBreaks = open.logicBreaks;
            out += L')';
            needSpace = true;
        } else if (s == L";") {
            out += L';';
            base = 0;
            parens.clear();
            listBreaks = logicBreaks = false;
            if (pretty) { out += L"\r\n"; newline(0); } else needSpace = true;
        } else if (s == L"." || s == L"::") {
            while (!out.empty() && out.back() == L' ') out.pop_back();
            out += s;
            needSpace = false;
        } else {
            const bool unary = (s == L"-" || s == L"+") && (i == 0 ||
                (tokens[i - 1].kind == SqlToken::Symbol && tokens[i - 1].text != L")") ||
                (tokens[i - 1].kind == SqlToken::Word && IsSqlKeyword(ToolUpper(tokens[i - 1].text))));
            const bool glued = !out.empty() && (out.back() == L'(' || out.back() == L'.' || out.back() == L' ' || out.back() == L'\n');
            if ((needSpace || pretty) && !glued) out += L' ';
            out += s;
            needSpace = !unary && !(s == L"*" && !out.empty() && out.size() >= 2 && out[out.size() - 2] == L'.');
        }
    }
    while (!out.empty() && (out.back() == L' ' || out.back() == L'\n' || out.back() == L'\r')) out.pop_back();
    // "a . b" spacing and "( x" artefacts
    std::wstring cleaned;
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i] == L' ' && i + 1 < out.size() && (out[i + 1] == L')' || out[i + 1] == L',') && i > 0 && out[i - 1] != L' ' && out[i - 1] != L'\n') continue;
        cleaned += out[i];
    }
    return cleaned;
}

void RunSqlTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    if (ToolTrim(input).empty()) { status = L"输入或选中 SQL 语句"; return; }
    output = FormatSql(input, action == 0);
    status = action == 0 ? L"已格式化（关键字大写）" : L"已压缩为一行（注释已去除）";
}

// ---- XML / HTML --------------------------------------------------------------------------

struct MarkupToken {
    enum Kind { Text, Open, Close, SelfClose, Comment, Other } kind;
    std::wstring text;
    std::wstring name;  // lower-case tag name
};

bool IsHtmlVoidElement(const std::wstring& name) {
    static const std::unordered_set<std::wstring> voids = {
        L"area", L"base", L"br", L"col", L"embed", L"hr", L"img", L"input", L"link", L"meta", L"param", L"source", L"track", L"wbr"};
    return voids.count(name) != 0;
}

bool IsRawTextElement(const std::wstring& name) {
    return name == L"script" || name == L"style" || name == L"pre" || name == L"textarea";
}

std::vector<MarkupToken> MarkupTokens(const std::wstring& text, bool html) {
    std::vector<MarkupToken> tokens;
    for (size_t i = 0; i < text.size();) {
        if (text[i] != L'<') {
            size_t end = text.find(L'<', i);
            if (end == std::wstring::npos) end = text.size();
            tokens.push_back({MarkupToken::Text, text.substr(i, end - i), L""});
            i = end;
            continue;
        }
        const auto until = [&](const wchar_t* close, MarkupToken::Kind kind) {
            size_t end = text.find(close, i);
            end = end == std::wstring::npos ? text.size() : end + wcslen(close);
            tokens.push_back({kind, text.substr(i, end - i), L""});
            i = end;
        };
        if (text.compare(i, 4, L"<!--") == 0) { until(L"-->", MarkupToken::Comment); continue; }
        if (text.compare(i, 9, L"<![CDATA[") == 0) { until(L"]]>", MarkupToken::Other); continue; }
        if (text.compare(i, 2, L"<!") == 0 || text.compare(i, 2, L"<?") == 0) { until(L">", MarkupToken::Other); continue; }
        // A tag: quotes may contain '>'.
        size_t end = i + 1;
        wchar_t quote = 0;
        for (; end < text.size(); ++end) {
            if (quote) { if (text[end] == quote) quote = 0; }
            else if (text[end] == L'"' || text[end] == L'\'') quote = text[end];
            else if (text[end] == L'>') break;
        }
        end = std::min(end + 1, text.size());
        std::wstring tag = text.substr(i, end - i);
        const bool closing = tag.size() > 1 && tag[1] == L'/';
        size_t nameStart = closing ? 2 : 1, nameEnd = nameStart;
        while (nameEnd < tag.size() && !iswspace(tag[nameEnd]) && tag[nameEnd] != L'>' && tag[nameEnd] != L'/') ++nameEnd;
        const std::wstring name = ToolLower(tag.substr(nameStart, nameEnd - nameStart));
        const bool selfClosing = !closing && (tag.size() >= 2 && tag[tag.size() - 2] == L'/');
        MarkupToken token{closing ? MarkupToken::Close : (selfClosing || (html && IsHtmlVoidElement(name))) ? MarkupToken::SelfClose : MarkupToken::Open, tag, name};
        tokens.push_back(token);
        i = end;
        if (token.kind == MarkupToken::Open && html && IsRawTextElement(name)) {
            // Contents kept as they are, up to the closing tag.
            const std::wstring lower = ToolLower(text);
            size_t close = lower.find(L"</" + name, i);
            if (close == std::wstring::npos) close = text.size();
            if (close > i) tokens.push_back({MarkupToken::Other, text.substr(i, close - i), L"#raw"});
            i = close;
        }
    }
    return tokens;
}

std::wstring CollapseSpaces(std::wstring_view text) {
    std::wstring out;
    bool space = false;
    for (const wchar_t c : text) {
        if (iswspace(c)) { space = true; continue; }
        if (space && !out.empty()) out += L' ';
        space = false;
        out += c;
    }
    return out;
}

std::wstring FormatMarkup(const std::wstring& text, bool pretty, bool& html) {
    const std::wstring lower = ToolLower(text.substr(0, 4000));
    html = lower.find(L"<!doctype html") != std::wstring::npos || lower.find(L"<html") != std::wstring::npos ||
           lower.find(L"<div") != std::wstring::npos || lower.find(L"<body") != std::wstring::npos || lower.find(L"<p>") != std::wstring::npos ||
           lower.find(L"<span") != std::wstring::npos || lower.find(L"<br") != std::wstring::npos;
    const std::vector<MarkupToken> tokens = MarkupTokens(text, html);
    std::wstring out;
    int depth = 0;
    const auto newline = [&] {
        if (out.empty()) return;
        out += L"\r\n";
        for (int i = 0; i < depth; ++i) out += L"  ";
    };
    for (size_t i = 0; i < tokens.size(); ++i) {
        const MarkupToken& token = tokens[i];
        if (!pretty) {
            if (token.kind == MarkupToken::Comment && token.text.rfind(L"<!--[if", 0) != 0) continue;
            if (token.kind == MarkupToken::Text) {
                const std::wstring collapsed = CollapseSpaces(token.text);
                if (!collapsed.empty()) {
                    if (html && iswspace(token.text.front()) && !out.empty()) out += L' ';
                    out += collapsed;
                    if (html && iswspace(token.text.back())) out += L' ';
                }
            } else {
                out += token.text;
            }
            continue;
        }
        switch (token.kind) {
        case MarkupToken::Text: {
            const std::wstring collapsed = CollapseSpaces(token.text);
            if (!collapsed.empty()) { newline(); out += collapsed; }
            break;
        }
        case MarkupToken::Open: {
            newline();
            if (html) {
                static const std::unordered_set<std::wstring> inlineTags = {L"a", L"b", L"i", L"em", L"strong", L"span", L"code", L"small",
                    L"sub", L"sup", L"u", L"s", L"label", L"abbr", L"mark", L"kbd", L"q", L"cite", L"br", L"img"};
                std::wstring line = token.text;
                int level = 0;
                size_t end = i + 1;
                bool simple = true;
                for (; end < tokens.size(); ++end) {
                    const MarkupToken& t = tokens[end];
                    if (t.kind == MarkupToken::Close && t.name == token.name && level == 0) break;
                    if (t.kind == MarkupToken::Text) { line += CollapseSpaces(t.text).empty() ? L"" : (iswspace(t.text.front()) && line.back() != L'>' ? L" " : L"") + CollapseSpaces(t.text) + (iswspace(t.text.back()) ? L" " : L""); continue; }
                    if ((t.kind == MarkupToken::Open || t.kind == MarkupToken::Close || t.kind == MarkupToken::SelfClose) && inlineTags.count(t.name)) {
                        level += t.kind == MarkupToken::Open ? 1 : t.kind == MarkupToken::Close ? -1 : 0;
                        if (!line.empty() && line.back() == L' ' && t.kind == MarkupToken::Close) line.pop_back();
                        line += t.text;
                        continue;
                    }
                    simple = false;
                    break;
                }
                if (simple && end < tokens.size() && end > i + 1 && line.size() <= 120) {
                    out += line + tokens[end].text;
                    i = end;
                    break;
                }
            }
            out += token.text;
            // <a>short text</a> stays on one line.
            if (i + 2 < tokens.size() && tokens[i + 1].kind == MarkupToken::Text && tokens[i + 2].kind == MarkupToken::Close &&
                tokens[i + 2].name == token.name && CollapseSpaces(tokens[i + 1].text).size() <= 80 &&
                tokens[i + 1].text.find(L'\n') == std::wstring::npos) {
                out += CollapseSpaces(tokens[i + 1].text) + tokens[i + 2].text;
                i += 2;
            } else if (i + 1 < tokens.size() && tokens[i + 1].kind == MarkupToken::Close && tokens[i + 1].name == token.name) {
                out += tokens[i + 1].text;
                ++i;
            } else {
                ++depth;
            }
            break;
        }
        case MarkupToken::Close:
            depth = std::max(0, depth - 1);
            newline();
            out += token.text;
            break;
        case MarkupToken::SelfClose:
        case MarkupToken::Comment:
            newline();
            out += token.text;
            break;
        case MarkupToken::Other:
            if (token.name == L"#raw") {
                // script / style / pre: as written, only trimmed blank edges
                std::wstring raw = token.text;
                while (!raw.empty() && (raw.back() == L' ' || raw.back() == L'\t' || raw.back() == L'\r' || raw.back() == L'\n')) raw.pop_back();
                size_t start = 0;
                while (start < raw.size() && (raw[start] == L'\r' || raw[start] == L'\n')) ++start;
                if (start < raw.size()) { out += L"\r\n"; out += raw.substr(start); }
            } else {
                newline();
                out += token.text;
            }
            break;
        }
    }
    return out;
}

void RunMarkupTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    if (ToolTrim(input).empty()) { status = L"输入或选中 XML / HTML"; return; }
    bool html = false;
    output = FormatMarkup(input, action == 0, html);
    status = std::wstring(html ? L"按 HTML 处理" : L"按 XML 处理") + (action == 0 ? L"，已格式化（script / style / pre 内容保持原样）" : L"，已压缩（注释已去除）");
}

// ---- A small data tree for conversions ---------------------------------------------------

struct DataValue {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    std::wstring text;  // Bool: true/false, Number: as written, String: the value
    std::vector<DataValue> items;
    std::vector<std::pair<std::wstring, DataValue>> members;
    static DataValue Make(Type type, std::wstring text = {}) { DataValue v; v.type = type; v.text = std::move(text); return v; }
};

class JsonReader {
public:
    explicit JsonReader(std::wstring_view text) : text_(text) {}
    bool Read(DataValue& value, std::wstring& error) {
        Space();
        if (position_ < text_.size() && text_[position_] == 0xFEFF) ++position_;
        if (!Value(value, 0)) { error = Where() + error_; return false; }
        Space();
        if (position_ < text_.size()) { error = Where() + L"JSON 结束后还有多余的内容"; return false; }
        return true;
    }

private:
    std::wstring Where() const {
        size_t line = 1;
        for (size_t i = 0; i < position_ && i < text_.size(); ++i) if (text_[i] == L'\n') ++line;
        return L"第 " + std::to_wstring(line) + L" 行：";
    }
    void Space() {
        while (position_ < text_.size()) {
            const wchar_t c = text_[position_];
            if (iswspace(c)) { ++position_; continue; }
            if (c == L'/' && position_ + 1 < text_.size() && text_[position_ + 1] == L'/') {  // tolerate comments
                while (position_ < text_.size() && text_[position_] != L'\n') ++position_;
                continue;
            }
            if (c == L'/' && position_ + 1 < text_.size() && text_[position_ + 1] == L'*') {
                const size_t end = text_.find(L"*/", position_ + 2);
                position_ = end == std::wstring_view::npos ? text_.size() : end + 2;
                continue;
            }
            break;
        }
    }
    bool String(std::wstring& out) {
        ++position_;
        while (position_ < text_.size() && text_[position_] != L'"') {
            wchar_t c = text_[position_++];
            if (c == L'\\' && position_ < text_.size()) {
                const wchar_t e = text_[position_++];
                switch (e) {
                case L'n': c = L'\n'; break;
                case L't': c = L'\t'; break;
                case L'r': c = L'\r'; break;
                case L'b': c = L'\b'; break;
                case L'f': c = L'\f'; break;
                case L'u':
                    if (position_ + 4 <= text_.size()) {
                        c = static_cast<wchar_t>(wcstoul(std::wstring(text_.substr(position_, 4)).c_str(), nullptr, 16));
                        position_ += 4;
                    }
                    break;
                default: c = e; break;
                }
            }
            out += c;
        }
        if (position_ >= text_.size()) { error_ = L"字符串没有结束"; return false; }
        ++position_;
        return true;
    }
    bool Value(DataValue& value, int depth) {
        if (depth > 500) { error_ = L"嵌套太深"; return false; }
        Space();
        if (position_ >= text_.size()) { error_ = L"JSON 意外结束"; return false; }
        const wchar_t c = text_[position_];
        if (c == L'{' || c == L'[') {
            const bool object = c == L'{';
            value.type = object ? DataValue::Object : DataValue::Array;
            ++position_;
            Space();
            if (position_ < text_.size() && text_[position_] == (object ? L'}' : L']')) { ++position_; return true; }
            for (;;) {
                Space();
                if (object) {
                    std::wstring key;
                    if (position_ >= text_.size() || text_[position_] != L'"') { error_ = L"应为带引号的键名"; return false; }
                    if (!String(key)) return false;
                    Space();
                    if (position_ >= text_.size() || text_[position_] != L':') { error_ = L"缺少冒号"; return false; }
                    ++position_;
                    DataValue child;
                    if (!Value(child, depth + 1)) return false;
                    value.members.emplace_back(std::move(key), std::move(child));
                } else {
                    DataValue child;
                    if (!Value(child, depth + 1)) return false;
                    value.items.push_back(std::move(child));
                }
                Space();
                if (position_ < text_.size() && text_[position_] == L',') {
                    ++position_;
                    Space();
                    if (position_ < text_.size() && text_[position_] == (object ? L'}' : L']')) { ++position_; return true; }
                    continue;
                }
                if (position_ < text_.size() && text_[position_] == (object ? L'}' : L']')) { ++position_; return true; }
                error_ = L"缺少逗号或括号";
                return false;
            }
        }
        if (c == L'"') { value.type = DataValue::String; return String(value.text); }
        const size_t start = position_;
        while (position_ < text_.size() && (iswalnum(text_[position_]) || wcschr(L"+-.", text_[position_]))) ++position_;
        const std::wstring word(text_.substr(start, position_ - start));
        if (word == L"true" || word == L"false") { value = DataValue::Make(DataValue::Bool, word); return true; }
        if (word == L"null") { value = DataValue::Make(DataValue::Null); return true; }
        if (!word.empty() && (iswdigit(word[0]) || word[0] == L'-' || word[0] == L'.')) { value = DataValue::Make(DataValue::Number, word); return true; }
        error_ = L"无法识别的值";
        return false;
    }
    std::wstring_view text_;
    size_t position_ = 0;
    std::wstring error_;
};

std::wstring JsonQuote(const std::wstring& text) {
    std::wstring out = L"\"";
    for (const wchar_t c : text) {
        switch (c) {
        case L'"': out += L"\\\""; break;
        case L'\\': out += L"\\\\"; break;
        case L'\n': out += L"\\n"; break;
        case L'\r': out += L"\\r"; break;
        case L'\t': out += L"\\t"; break;
        default:
            if (c < 0x20) { wchar_t buffer[8]{}; swprintf_s(buffer, L"\\u%04x", static_cast<unsigned>(c)); out += buffer; }
            else out += c;
        }
    }
    return out + L"\"";
}

void WriteJson(const DataValue& value, int depth, std::wstring& out) {
    const auto indent = [&](int level) { out += L"\r\n"; for (int i = 0; i < level; ++i) out += L"  "; };
    switch (value.type) {
    case DataValue::Null: out += L"null"; break;
    case DataValue::Bool: case DataValue::Number: out += value.text; break;
    case DataValue::String: out += JsonQuote(value.text); break;
    case DataValue::Array:
        if (value.items.empty()) { out += L"[]"; break; }
        out += L'[';
        for (size_t i = 0; i < value.items.size(); ++i) { if (i) out += L','; indent(depth + 1); WriteJson(value.items[i], depth + 1, out); }
        indent(depth);
        out += L']';
        break;
    case DataValue::Object:
        if (value.members.empty()) { out += L"{}"; break; }
        out += L'{';
        for (size_t i = 0; i < value.members.size(); ++i) {
            if (i) out += L',';
            indent(depth + 1);
            out += JsonQuote(value.members[i].first) + L": ";
            WriteJson(value.members[i].second, depth + 1, out);
        }
        indent(depth);
        out += L'}';
        break;
    }
}

// A plain scalar ("abc", "12", "true") as a typed value, for YAML, CSV and query strings.
DataValue TypedScalar(const std::wstring& text, bool quoted) {
    if (quoted) return DataValue::Make(DataValue::String, text);
    const std::wstring lower = ToolLower(text);
    if (lower.empty() || lower == L"null" || lower == L"~") return DataValue::Make(DataValue::Null);
    if (lower == L"true" || lower == L"false") return DataValue::Make(DataValue::Bool, lower);
    if (lower == L"yes" || lower == L"on") return DataValue::Make(DataValue::Bool, L"true");
    if (lower == L"no" || lower == L"off") return DataValue::Make(DataValue::Bool, L"false");
    static const std::wregex number(LR"(^-?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?$)");
    if (std::regex_match(text, number)) return DataValue::Make(DataValue::Number, text);
    return DataValue::Make(DataValue::String, text);
}

// ---- YAML --------------------------------------------------------------------------------

bool YamlNeedsQuotes(const std::wstring& text) {
    if (text.empty()) return true;
    if (TypedScalar(text, false).type != DataValue::String) return true;  // would read back as a number / bool / null
    if (iswspace(text.front()) || iswspace(text.back())) return true;
    if (wcschr(L"-?:,[]{}#&*!|>'\"%@`", text.front()) != nullptr) return true;
    if (text.find(L": ") != std::wstring::npos || text.find(L" #") != std::wstring::npos || text.back() == L':') return true;
    for (const wchar_t c : text) if (c < 0x20) return true;
    return false;
}

std::wstring YamlScalar(const DataValue& value) {
    switch (value.type) {
    case DataValue::Null: return L"null";
    case DataValue::Bool: case DataValue::Number: return value.text;
    case DataValue::String: return YamlNeedsQuotes(value.text) ? JsonQuote(value.text) : value.text;
    case DataValue::Array: return L"[]";
    default: return L"{}";
    }
}

void WriteYaml(const DataValue& value, int indent, std::wstring& out) {
    const std::wstring pad(static_cast<size_t>(indent), L' ');
    const auto isEmptyContainer = [](const DataValue& v) {
        return (v.type == DataValue::Array && v.items.empty()) || (v.type == DataValue::Object && v.members.empty());
    };
    if (value.type == DataValue::Object) {
        for (const auto& [key, child] : value.members) {
            out += pad + (YamlNeedsQuotes(key) ? JsonQuote(key) : key) + L":";
            if ((child.type == DataValue::Object || child.type == DataValue::Array) && !isEmptyContainer(child)) {
                out += L"\r\n";
                WriteYaml(child, child.type == DataValue::Array ? indent : indent + 2, out);
            } else {
                out += L" " + YamlScalar(child) + L"\r\n";
            }
        }
    } else if (value.type == DataValue::Array) {
        for (const DataValue& item : value.items) {
            if (item.type == DataValue::Object && !item.members.empty()) {
                std::wstring nested;
                WriteYaml(item, indent + 2, nested);
                out += pad + L"- " + nested.substr(static_cast<size_t>(indent) + 2);  // first key on the dash line
            } else if (item.type == DataValue::Array && !item.items.empty()) {
                out += pad + L"-\r\n";
                WriteYaml(item, indent + 2, out);
            } else {
                out += pad + L"- " + YamlScalar(item) + L"\r\n";
            }
        }
    } else {
        out += pad + YamlScalar(value) + L"\r\n";
    }
}

// Block-style YAML (maps, sequences, scalars, quoted strings, | and > text,
// flow [a, b] / {a: b}). Enough for configuration files.
class YamlReader {
public:
    bool Read(const std::wstring& text, DataValue& value, std::wstring& error) {
        for (std::wstring line : ToolLines(text)) {
            const std::wstring trimmed = ToolTrim(line);
            if (trimmed == L"---" || trimmed == L"...") {
                if (!lines_.empty()) { error = L"暂不支持包含多个文档（---）的 YAML"; return false; }
                continue;
            }
            lines_.push_back(line);
        }
        size_t index = Next(0);
        if (index >= lines_.size()) { value = DataValue::Make(DataValue::Null); return true; }
        if (!Block(index, Indent(lines_[index]), value, error)) return false;
        index = Next(index);
        if (index < lines_.size()) { error = L"第 " + std::to_wstring(index + 1) + L" 行：缩进不一致"; return false; }
        return true;
    }

private:
    static int Indent(const std::wstring& line) {
        int n = 0;
        while (n < static_cast<int>(line.size()) && line[static_cast<size_t>(n)] == L' ') ++n;
        return n;
    }
    static std::wstring StripComment(const std::wstring& text) {
        wchar_t quote = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            if (quote) { if (text[i] == quote) quote = 0; continue; }
            if (text[i] == L'"' || text[i] == L'\'') { if (i == 0 || iswspace(text[i - 1]) || text[i - 1] == L':' || text[i - 1] == L'-' || text[i - 1] == L'[' || text[i - 1] == L',') quote = text[i]; continue; }
            if (text[i] == L'#' && (i == 0 || iswspace(text[i - 1]))) return ToolTrim(text.substr(0, i));
        }
        return ToolTrim(text);
    }
    size_t Next(size_t index) const {
        while (index < lines_.size()) {
            const std::wstring trimmed = ToolTrim(lines_[index]);
            if (!trimmed.empty() && trimmed[0] != L'#') break;
            ++index;
        }
        return index;
    }
    // "key: rest" -> position of the colon, or npos.
    static size_t KeyColon(const std::wstring& text) {
        wchar_t quote = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            if (quote) { if (text[i] == quote) quote = 0; continue; }
            if ((text[i] == L'"' || text[i] == L'\'') && i == 0) { quote = text[i]; continue; }
            if (text[i] == L'[' || text[i] == L'{') return std::wstring::npos;
            if (text[i] == L':' && (i + 1 == text.size() || text[i + 1] == L' ')) return i;
        }
        return std::wstring::npos;
    }
    static std::wstring Unquote(const std::wstring& text, bool& quoted) {
        quoted = text.size() >= 2 && ((text.front() == L'"' && text.back() == L'"') || (text.front() == L'\'' && text.back() == L'\''));
        if (!quoted) return text;
        if (text.front() == L'\'') {
            std::wstring out;
            for (size_t i = 1; i + 1 < text.size(); ++i) { out += text[i]; if (text[i] == L'\'' && text[i + 1] == L'\'') ++i; }
            return out;
        }
        DataValue value;
        std::wstring error;
        JsonReader reader(text);
        return reader.Read(value, error) ? value.text : text.substr(1, text.size() - 2);
    }
    // Flow collections: [a, "b", {c: 1}]
    static bool Flow(const std::wstring& text, size_t& position, DataValue& value) {
        while (position < text.size() && iswspace(text[position])) ++position;
        if (position >= text.size()) return false;
        const wchar_t c = text[position];
        if (c == L'[' || c == L'{') {
            const bool object = c == L'{';
            value.type = object ? DataValue::Object : DataValue::Array;
            ++position;
            for (;;) {
                while (position < text.size() && iswspace(text[position])) ++position;
                if (position < text.size() && text[position] == (object ? L'}' : L']')) { ++position; return true; }
                if (object) {
                    size_t colon = position;
                    while (colon < text.size() && text[colon] != L':') ++colon;
                    bool quoted = false;
                    const std::wstring key = Unquote(ToolTrim(text.substr(position, colon - position)), quoted);
                    position = colon + 1;
                    DataValue child;
                    if (!Flow(text, position, child)) return false;
                    value.members.emplace_back(key, std::move(child));
                } else {
                    DataValue child;
                    if (!Flow(text, position, child)) return false;
                    value.items.push_back(std::move(child));
                }
                while (position < text.size() && iswspace(text[position])) ++position;
                if (position < text.size() && text[position] == L',') ++position;
            }
        }
        size_t end = position;
        if (c == L'"' || c == L'\'') {
            ++end;
            while (end < text.size() && text[end] != c) { if (text[end] == L'\\' && c == L'"') ++end; ++end; }
            ++end;
        } else {
            while (end < text.size() && text[end] != L',' && text[end] != L']' && text[end] != L'}') ++end;
        }
        bool quoted = false;
        const std::wstring raw = Unquote(ToolTrim(text.substr(position, std::min(end, text.size()) - position)), quoted);
        value = TypedScalar(raw, quoted);
        position = std::min(end, text.size());
        return true;
    }
    DataValue Scalar(const std::wstring& text, size_t& index, int parentIndent) {
        if (!text.empty() && (text[0] == L'[' || text[0] == L'{')) {
            size_t position = 0;
            DataValue value;
            if (Flow(text, position, value)) return value;
        }
        if (!text.empty() && (text[0] == L'|' || text[0] == L'>')) {  // block text on the following deeper lines
            const bool folded = text[0] == L'>';
            std::wstring out;
            int blockIndent = -1;
            while (index + 1 < lines_.size()) {
                const std::wstring& line = lines_[index + 1];
                if (!ToolTrim(line).empty() && Indent(line) <= parentIndent) break;
                ++index;
                if (ToolTrim(line).empty()) { out += L"\n"; continue; }
                if (blockIndent < 0) blockIndent = Indent(line);
                std::wstring content = line.substr(static_cast<size_t>(std::min(blockIndent, Indent(line))));
                if (folded && !out.empty() && out.back() != L'\n') out += L' ';
                out += content;
                if (!folded) out += L"\n";
            }
            while (!out.empty() && out.back() == L'\n') out.pop_back();
            if (text.find(L'-') == std::wstring::npos) out += L"\n";  // "|-" / ">-" drop the final line break
            return DataValue::Make(DataValue::String, out);
        }
        bool quoted = false;
        const std::wstring raw = Unquote(text, quoted);
        return TypedScalar(raw, quoted);
    }
    bool Block(size_t& index, int indent, DataValue& value, std::wstring& error) {
        index = Next(index);
        const std::wstring first = StripComment(lines_[index]);
        if (first.rfind(L"- ", 0) == 0 || first == L"-") {
            value.type = DataValue::Array;
            while (index < lines_.size() && Indent(lines_[index]) == indent) {
                const std::wstring body = StripComment(lines_[index]);
                if (body != L"-" && body.rfind(L"- ", 0) != 0) break;
                const std::wstring rest = body.size() > 1 ? ToolTrim(body.substr(2)) : L"";
                DataValue item;
                if (rest.empty()) {
                    const size_t next = Next(index + 1);
                    if (next < lines_.size() && Indent(lines_[next]) > indent) {
                        index = next;
                        if (!Block(index, Indent(lines_[next]), item, error)) return false;
                    } else {
                        index = index + 1;
                    }
                } else if (KeyColon(rest) != std::wstring::npos) {
                    // "- key: value" starts a map indented at the key
                    const int itemIndent = static_cast<int>(lines_[index].find(rest, static_cast<size_t>(indent) + 1));
                    lines_[index] = std::wstring(static_cast<size_t>(itemIndent), L' ') + rest;
                    if (!Block(index, itemIndent, item, error)) return false;
                } else {
                    item = Scalar(rest, index, indent);
                    ++index;
                }
                value.items.push_back(std::move(item));
                index = Next(index);
            }
            return true;
        }
        if (KeyColon(first) == std::wstring::npos) {
            value = Scalar(first, index, indent - 1);
            ++index;
            return true;
        }
        value.type = DataValue::Object;
        while (index < lines_.size() && Indent(lines_[index]) == indent) {
            const std::wstring body = StripComment(lines_[index]);
            const size_t colon = KeyColon(body);
            if (colon == std::wstring::npos) { error = L"第 " + std::to_wstring(index + 1) + L" 行：应为“键: 值”"; return false; }
            bool quoted = false;
            const std::wstring key = Unquote(ToolTrim(body.substr(0, colon)), quoted);
            const std::wstring rest = ToolTrim(body.substr(colon + 1));
            DataValue child;
            if (rest.empty()) {
                const size_t next = Next(index + 1);
                if (next < lines_.size() && (Indent(lines_[next]) > indent ||
                    (Indent(lines_[next]) == indent && StripComment(lines_[next]).rfind(L"- ", 0) == 0))) {
                    index = next;
                    if (!Block(index, Indent(lines_[next]), child, error)) return false;
                } else {
                    index = index + 1;
                }
            } else {
                child = Scalar(rest, index, indent);
                ++index;
            }
            value.members.emplace_back(key, std::move(child));
            index = Next(index);
        }
        return true;
    }
    std::vector<std::wstring> lines_;
};

// ---- CSV ---------------------------------------------------------------------------------

std::vector<std::vector<std::wstring>> ReadCsv(const std::wstring& text, wchar_t& delimiter) {
    const size_t firstBreak = text.find_first_of(L"\r\n");
    const std::wstring firstLine = text.substr(0, firstBreak);
    const auto count = [&](wchar_t c) { return std::count(firstLine.begin(), firstLine.end(), c); };
    delimiter = count(L'\t') > count(L',') && count(L'\t') >= count(L';') ? L'\t' : count(L';') > count(L',') ? L';' : L',';
    std::vector<std::vector<std::wstring>> rows(1);
    std::wstring field;
    bool quoted = false, fieldStarted = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const wchar_t c = text[i];
        if (quoted) {
            if (c == L'"') {
                if (i + 1 < text.size() && text[i + 1] == L'"') { field += L'"'; ++i; }
                else quoted = false;
            } else {
                field += c;
            }
        } else if (c == L'"' && !fieldStarted) {
            quoted = fieldStarted = true;
        } else if (c == delimiter) {
            rows.back().push_back(field);
            field.clear();
            fieldStarted = false;
        } else if (c == L'\r' || c == L'\n') {
            if (c == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n') ++i;
            rows.back().push_back(field);
            field.clear();
            fieldStarted = false;
            rows.emplace_back();
        } else {
            field += c;
            fieldStarted = true;
        }
    }
    if (fieldStarted || !field.empty() || !rows.back().empty()) rows.back().push_back(field);
    while (!rows.empty() && (rows.back().empty() || (rows.back().size() == 1 && rows.back()[0].empty()))) rows.pop_back();
    return rows;
}

std::wstring ToolCsvCell(const std::wstring& text) {
    if (text.find_first_of(L",\"\r\n") == std::wstring::npos && (text.empty() || (!iswspace(text.front()) && !iswspace(text.back())))) return text;
    std::wstring out = L"\"";
    for (const wchar_t c : text) { out += c; if (c == L'"') out += L'"'; }
    return out + L"\"";
}

std::wstring ScalarText(const DataValue& value) {
    switch (value.type) {
    case DataValue::Null: return L"";
    case DataValue::Array: case DataValue::Object: { std::wstring json; WriteJson(value, 0, json); return CollapseSpaces(json); }
    default: return value.text;
    }
}

// Nested objects become "a.b" columns.
void FlattenRow(const DataValue& value, const std::wstring& prefix, std::vector<std::pair<std::wstring, std::wstring>>& cells) {
    if (value.type == DataValue::Object && !value.members.empty()) {
        for (const auto& [key, child] : value.members) FlattenRow(child, prefix.empty() ? key : prefix + L"." + key, cells);
    } else {
        cells.emplace_back(prefix.empty() ? L"value" : prefix, ScalarText(value));
    }
}

// ---- XML from data -----------------------------------------------------------------------

std::wstring XmlEscape(const std::wstring& text) {
    std::wstring out;
    for (const wchar_t c : text) {
        switch (c) {
        case L'&': out += L"&amp;"; break;
        case L'<': out += L"&lt;"; break;
        case L'>': out += L"&gt;"; break;
        case L'"': out += L"&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

std::wstring XmlName(const std::wstring& key) {
    std::wstring name;
    for (const wchar_t c : key) name += (iswalnum(c) || c == L'_' || c == L'-' || c == L'.' || c > 0x7F) ? c : L'_';
    if (name.empty() || iswdigit(name[0]) || name[0] == L'-' || name[0] == L'.') name = L"_" + name;
    return name;
}

void WriteXml(const DataValue& value, const std::wstring& name, int depth, std::wstring& out) {
    const std::wstring pad(static_cast<size_t>(depth) * 2, L' ');
    if (value.type == DataValue::Array) {
        for (const DataValue& item : value.items) WriteXml(item, name, depth, out);
        return;
    }
    if (value.type == DataValue::Object) {
        out += pad + L"<" + name + L">\r\n";
        for (const auto& [key, child] : value.members) WriteXml(child, XmlName(key), depth + 1, out);
        out += pad + L"</" + name + L">\r\n";
        return;
    }
    if (value.type == DataValue::Null) { out += pad + L"<" + name + L"/>\r\n"; return; }
    out += pad + L"<" + name + L">" + XmlEscape(value.text) + L"</" + name + L">\r\n";
}

// ---- Query strings -----------------------------------------------------------------------

std::wstring PercentDecode(const std::wstring& text) {
    std::string bytes;
    const std::string utf8 = WideToUtf8(text);
    for (size_t i = 0; i < utf8.size(); ++i) {
        if (utf8[i] == '+') bytes += ' ';
        else if (utf8[i] == '%' && i + 2 < utf8.size() && isxdigit(static_cast<unsigned char>(utf8[i + 1])) && isxdigit(static_cast<unsigned char>(utf8[i + 2]))) {
            bytes += static_cast<char>(std::stoi(utf8.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            bytes += utf8[i];
        }
    }
    return Utf8ToWide(bytes);
}

std::wstring PercentEncode(const std::wstring& text) {
    std::wstring out;
    for (const unsigned char c : WideToUtf8(text)) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<wchar_t>(c);
        else { wchar_t buffer[4]{}; swprintf_s(buffer, L"%%%02X", c); out += buffer; }
    }
    return out;
}

void AddQueryPairs(const DataValue& value, const std::wstring& prefix, std::vector<std::wstring>& pairs) {
    if (value.type == DataValue::Object) {
        for (const auto& [key, child] : value.members) AddQueryPairs(child, prefix.empty() ? key : prefix + L"[" + key + L"]", pairs);
    } else if (value.type == DataValue::Array) {
        for (const DataValue& item : value.items) AddQueryPairs(item, prefix, pairs);
    } else {
        pairs.push_back(PercentEncode(prefix) + L"=" + PercentEncode(ScalarText(value)));
    }
}

// ---- The conversion tool ------------------------------------------------------------------

enum ConvertAction { kConvJsonYaml, kConvYamlJson, kConvJsonCsv, kConvCsvJson, kConvJsonXml, kConvQueryJson, kConvJsonQuery, kConvActionCount };
const wchar_t* const kConvertActionNames[kConvActionCount] = {
    L"JSON → YAML", L"YAML → JSON", L"JSON → CSV", L"CSV → JSON", L"JSON → XML", L"URL 参数 → JSON", L"JSON → URL 参数"};

bool ReadJsonForTool(const std::wstring& input, DataValue& value, std::wstring& status) {
    std::wstring error;
    JsonReader reader(input);
    if (!reader.Read(value, error)) { status = L"JSON 有误：" + error; return false; }
    return true;
}

void RunConvertTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    if (ToolTrim(input).empty()) { status = L"输入或选中要转换的内容"; return; }
    DataValue value;
    std::wstring error;
    switch (action) {
    case kConvJsonYaml:
        if (!ReadJsonForTool(input, value, status)) return;
        WriteYaml(value, 0, output);
        while (!output.empty() && (output.back() == L'\n' || output.back() == L'\r')) output.pop_back();
        status = L"已转换为 YAML";
        return;
    case kConvYamlJson: {
        YamlReader reader;
        if (!reader.Read(input, value, error)) { status = L"YAML 有误：" + error; return; }
        WriteJson(value, 0, output);
        status = L"已转换为 JSON";
        return;
    }
    case kConvJsonCsv: {
        if (!ReadJsonForTool(input, value, status)) return;
        std::vector<DataValue> records;
        if (value.type == DataValue::Array) records = value.items;
        else records.push_back(value);
        std::vector<std::wstring> columns;
        std::vector<std::vector<std::pair<std::wstring, std::wstring>>> rows;
        bool arrays = !records.empty() && std::all_of(records.begin(), records.end(), [](const DataValue& v) { return v.type == DataValue::Array; });
        if (arrays) {
            for (const DataValue& record : records) {
                std::vector<std::wstring> cells;
                for (const DataValue& cell : record.items) cells.push_back(ToolCsvCell(ScalarText(cell)));
                output += ToolJoin(cells, L",") + L"\r\n";
            }
        } else {
            for (const DataValue& record : records) {
                std::vector<std::pair<std::wstring, std::wstring>> cells;
                FlattenRow(record, L"", cells);
                for (const auto& cell : cells) if (std::find(columns.begin(), columns.end(), cell.first) == columns.end()) columns.push_back(cell.first);
                rows.push_back(std::move(cells));
            }
            std::vector<std::wstring> header;
            for (const std::wstring& column : columns) header.push_back(ToolCsvCell(column));
            output = ToolJoin(header, L",") + L"\r\n";
            for (const auto& row : rows) {
                std::vector<std::wstring> cells;
                for (const std::wstring& column : columns) {
                    const auto it = std::find_if(row.begin(), row.end(), [&](const auto& cell) { return cell.first == column; });
                    cells.push_back(it == row.end() ? L"" : ToolCsvCell(it->second));
                }
                output += ToolJoin(cells, L",") + L"\r\n";
            }
        }
        while (!output.empty() && (output.back() == L'\n' || output.back() == L'\r')) output.pop_back();
        status = L"共 " + std::to_wstring(records.size()) + L" 行" + (arrays ? L"" : L"，" + std::to_wstring(columns.size()) + L" 列（嵌套对象展开为 a.b 列）");
        return;
    }
    case kConvCsvJson: {
        wchar_t delimiter = L',';
        const auto rows = ReadCsv(input, delimiter);
        if (rows.empty()) { status = L"没有数据"; return; }
        value.type = DataValue::Array;
        for (size_t r = 1; r < rows.size(); ++r) {
            DataValue record = DataValue::Make(DataValue::Object);
            for (size_t c = 0; c < rows[0].size(); ++c) {
                const std::wstring cell = c < rows[r].size() ? rows[r][c] : L"";
                DataValue typed = TypedScalar(cell, false);
                if (typed.type == DataValue::Bool && cell != L"true" && cell != L"false") typed = DataValue::Make(DataValue::String, cell);
                if (typed.type == DataValue::Null && !cell.empty()) typed = DataValue::Make(DataValue::String, cell);
                if (typed.type == DataValue::Number && cell.size() > 1 && cell[0] == L'0' && cell[1] != L'.') typed = DataValue::Make(DataValue::String, cell);  // 0123 stays text
                record.members.emplace_back(rows[0][c].empty() ? L"column" + std::to_wstring(c + 1) : rows[0][c], std::move(typed));
            }
            value.items.push_back(std::move(record));
        }
        WriteJson(value, 0, output);
        status = L"共 " + std::to_wstring(rows.size() - 1) + L" 条记录，" + std::to_wstring(rows[0].size()) + L" 列（第一行作为字段名，分隔符“" +
                 (delimiter == L'\t' ? std::wstring(L"Tab") : std::wstring(1, delimiter)) + L"”）";
        return;
    }
    case kConvJsonXml:
        if (!ReadJsonForTool(input, value, status)) return;
        output = L"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n";
        if (value.type == DataValue::Object && value.members.size() == 1 && value.members[0].second.type == DataValue::Object) {
            WriteXml(value.members[0].second, XmlName(value.members[0].first), 0, output);
        } else if (value.type == DataValue::Array) {
            output += L"<root>\r\n";
            WriteXml(value, L"item", 1, output);
            output += L"</root>\r\n";
        } else {
            WriteXml(value, L"root", 0, output);
        }
        while (!output.empty() && (output.back() == L'\n' || output.back() == L'\r')) output.pop_back();
        status = L"数组元素重复使用父级名称（顶层数组为 item）";
        return;
    case kConvQueryJson: {
        std::wstring query = ToolTrim(input);
        const size_t question = query.find(L'?');
        if (question != std::wstring::npos) query = query.substr(question + 1);
        const size_t hash = query.find(L'#');
        if (hash != std::wstring::npos) query.resize(hash);
        value.type = DataValue::Object;
        size_t count = 0;
        for (size_t start = 0; start <= query.size();) {
            size_t end = query.find(L'&', start);
            if (end == std::wstring::npos) end = query.size();
            const std::wstring pair = query.substr(start, end - start);
            start = end + 1;
            if (pair.empty()) { if (end == query.size()) break; continue; }
            const size_t equals = pair.find(L'=');
            const std::wstring key = PercentDecode(pair.substr(0, equals));
            const DataValue item = DataValue::Make(DataValue::String, equals == std::wstring::npos ? L"" : PercentDecode(pair.substr(equals + 1)));
            ++count;
            auto it = std::find_if(value.members.begin(), value.members.end(), [&](const auto& member) { return member.first == key; });
            if (it == value.members.end()) value.members.emplace_back(key, item);
            else if (it->second.type == DataValue::Array) it->second.items.push_back(item);
            else { DataValue list = DataValue::Make(DataValue::Array); list.items = {it->second, item}; it->second = list; }
            if (end == query.size()) break;
        }
        WriteJson(value, 0, output);
        status = L"共 " + std::to_wstring(count) + L" 个参数（已解码；重复的参数合并为数组）";
        return;
    }
    case kConvJsonQuery: {
        if (!ReadJsonForTool(input, value, status)) return;
        std::vector<std::wstring> pairs;
        AddQueryPairs(value, L"", pairs);
        output = ToolJoin(pairs, L"&");
        status = L"共 " + std::to_wstring(pairs.size()) + L" 个参数（数组为重复参数，嵌套对象为 a[b]）";
        return;
    }
    default:
        return;
    }
}

// ---- Types from JSON ---------------------------------------------------------------------

enum CodeLanguage { kCodeTypeScript, kCodeGo, kCodeJava, kCodeCSharp, kCodePython, kCodeLanguageCount };
const wchar_t* const kCodeLanguageNames[kCodeLanguageCount] = {L"TypeScript", L"Go", L"Java", L"C#", L"Python"};

struct InferredType {
    enum Kind { Unknown, Any, Bool, Int, Float, String, Object, Array } kind = Unknown;
    bool nullable = false;
    std::wstring className;                 // Object
    std::shared_ptr<InferredType> element;  // Array
};

struct InferredField {
    std::wstring key;
    InferredType type;
    bool optional = false;
};

struct InferredClass {
    std::wstring name;
    std::vector<InferredField> fields;
};

std::wstring PascalName(const std::wstring& key) {
    std::wstring name = ApplyNamingStyle(SplitIdentifierWords(key), kNamePascal);
    if (name.empty()) name = L"Item";
    if (iswdigit(name[0])) name = L"N" + name;
    return name;
}

std::wstring SingularName(const std::wstring& name) {
    const auto ends = [&](const wchar_t* suffix) { const size_t n = wcslen(suffix); return name.size() > n && name.compare(name.size() - n, n, suffix) == 0; };
    if (ends(L"ies")) return name.substr(0, name.size() - 3) + L"y";
    if (ends(L"sses") || ends(L"xes") || ends(L"ches") || ends(L"shes")) return name.substr(0, name.size() - 2);
    if (ends(L"s") && !ends(L"ss")) return name.substr(0, name.size() - 1);
    return name + L"Item";
}

class TypeInferrer {
public:
    std::vector<InferredClass> classes;

    InferredType Infer(const DataValue& value, const std::wstring& nameHint) {
        InferredType type;
        switch (value.type) {
        case DataValue::Null: type.kind = InferredType::Unknown; type.nullable = true; break;
        case DataValue::Bool: type.kind = InferredType::Bool; break;
        case DataValue::Number:
            type.kind = value.text.find_first_of(L".eE") == std::wstring::npos ? InferredType::Int : InferredType::Float;
            break;
        case DataValue::String: type.kind = InferredType::String; break;
        case DataValue::Object: {
            type.kind = InferredType::Object;
            type.className = ClassFor({&value}, nameHint);
            break;
        }
        case DataValue::Array: {
            type.kind = InferredType::Array;
            std::vector<const DataValue*> objects;
            InferredType element;
            for (const DataValue& item : value.items) {
                if (item.type == DataValue::Object) objects.push_back(&item);
                else element = Merge(element, Infer(item, SingularName(nameHint)));
            }
            if (!objects.empty()) {
                InferredType objectType;
                objectType.kind = InferredType::Object;
                objectType.className = ClassFor(objects, SingularName(nameHint));
                element = Merge(element, objectType);
            }
            type.element = std::make_shared<InferredType>(element);
            break;
        }
        }
        return type;
    }

private:
    static InferredType Merge(InferredType a, const InferredType& b) {
        if (b.kind == InferredType::Unknown) { a.nullable = a.nullable || b.nullable; return a; }
        if (a.kind == InferredType::Unknown) { InferredType result = b; result.nullable = result.nullable || a.nullable; return result; }
        InferredType result = a;
        result.nullable = a.nullable || b.nullable;
        if (a.kind == b.kind) return result;
        if ((a.kind == InferredType::Int && b.kind == InferredType::Float) || (a.kind == InferredType::Float && b.kind == InferredType::Int)) {
            result.kind = InferredType::Float;
            return result;
        }
        result.kind = InferredType::Any;
        return result;
    }

    std::wstring UniqueName(std::wstring name) {
        const std::wstring base = name;
        for (int n = 2; std::any_of(classes.begin(), classes.end(), [&](const InferredClass& c) { return c.name == name; }); ++n) name = base + std::to_wstring(n);
        return name;
    }

    // One class for objects of the same shape (array items are merged into one).
    std::wstring ClassFor(const std::vector<const DataValue*>& objects, const std::wstring& hint) {
        InferredClass result;
        result.name = UniqueName(PascalName(hint));
        const size_t slot = classes.size();
        classes.push_back(result);  // reserve the name before nested classes
        std::vector<InferredField> fields;
        for (const DataValue* object : objects) {
            for (const auto& [key, child] : object->members) {
                auto it = std::find_if(fields.begin(), fields.end(), [&](const InferredField& f) { return f.key == key; });
                const InferredType childType = Infer(child, key);
                if (it == fields.end()) fields.push_back({key, childType, false});
                else it->type = Merge(it->type, childType);
            }
        }
        for (InferredField& field : fields) {
            for (const DataValue* object : objects) {
                if (std::none_of(object->members.begin(), object->members.end(), [&](const auto& m) { return m.first == field.key; })) field.optional = true;
            }
        }
        classes[slot].fields = std::move(fields);
        return classes[slot].name;
    }
};

std::wstring GoFieldName(const std::wstring& key) {
    static const std::unordered_set<std::wstring> initialisms = {L"Id", L"Url", L"Uri", L"Http", L"Https", L"Api", L"Json", L"Xml", L"Html", L"Ip", L"Uuid", L"Sql", L"Cpu", L"Ui"};
    std::wstring out;
    for (const std::wstring& word : SplitIdentifierWords(key)) {
        const std::wstring capital = Capitalized(word);
        out += initialisms.count(capital) ? ToolUpper(word) : capital;
    }
    if (out.empty() || iswdigit(out[0])) out = L"F" + out;
    return out;
}

std::wstring TypeName(const InferredType& type, int language) {
    std::wstring name;
    const bool nullable = type.nullable;
    switch (type.kind) {
    case InferredType::Unknown:
    case InferredType::Any:
        name = language == kCodeTypeScript ? L"any" : language == kCodeGo ? L"interface{}" : language == kCodeJava ? L"Object" :
               language == kCodeCSharp ? L"object" : L"Any";
        return name;
    case InferredType::Bool:
        name = language == kCodeTypeScript ? L"boolean" : language == kCodeGo ? L"bool" : language == kCodeJava ? L"Boolean" : language == kCodeCSharp ? L"bool" : L"bool";
        break;
    case InferredType::Int:
        name = language == kCodeTypeScript ? L"number" : language == kCodeGo ? L"int64" : language == kCodeJava ? L"Long" : language == kCodeCSharp ? L"long" : L"int";
        break;
    case InferredType::Float:
        name = language == kCodeTypeScript ? L"number" : language == kCodeGo ? L"float64" : language == kCodeJava ? L"Double" : language == kCodeCSharp ? L"double" : L"float";
        break;
    case InferredType::String:
        name = language == kCodeTypeScript ? L"string" : language == kCodeGo ? L"string" : language == kCodeJava ? L"String" : language == kCodeCSharp ? L"string" : L"str";
        break;
    case InferredType::Object:
        name = type.className;
        break;
    case InferredType::Array: {
        const std::wstring element = type.element ? TypeName(*type.element, language) : TypeName(InferredType{}, language);
        name = language == kCodeTypeScript ? (element.find(L'|') != std::wstring::npos ? L"(" + element + L")[]" : element + L"[]") :
               language == kCodeGo ? L"[]" + element : language == kCodeJava ? L"List<" + element + L">" :
               language == kCodeCSharp ? L"List<" + element + L">" : L"List[" + element + L"]";
        break;
    }
    }
    if (!nullable) return name;
    switch (language) {
    case kCodeTypeScript: return name + L" | null";
    case kCodeGo: return type.kind == InferredType::Array ? name : L"*" + name;
    case kCodeCSharp: return name + L"?";
    case kCodePython: return L"Optional[" + name + L"]";
    default: return name;
    }
}

bool IsPlainIdentifier(const std::wstring& key) {
    if (key.empty() || iswdigit(key[0])) return false;
    return std::all_of(key.begin(), key.end(), [](wchar_t c) { return ToolIsAsciiAlnum(c) || c == L'_' || c == L'$'; });
}

std::wstring GenerateCode(const std::vector<InferredClass>& classes, int language) {
    std::wstring out;
    if (language == kCodeGo) out += L"package model\r\n\r\n";
    if (language == kCodeJava) out += L"import java.util.List;\r\nimport com.fasterxml.jackson.annotation.JsonProperty;\r\n\r\n";
    if (language == kCodeCSharp) out += L"using System.Collections.Generic;\r\nusing System.Text.Json.Serialization;\r\n\r\n";
    if (language == kCodePython) out += L"from dataclasses import dataclass\r\nfrom typing import Any, List, Optional\r\n\r\n";
    std::vector<const InferredClass*> order;
    for (const InferredClass& c : classes) order.push_back(&c);
    if (language == kCodePython) std::reverse(order.begin(), order.end());  // a class is used after it is defined
    for (size_t index = 0; index < order.size(); ++index) {
        const InferredClass& c = *order[index];
        if (index) out += L"\r\n";
        switch (language) {
        case kCodeTypeScript:
            out += L"export interface " + c.name + L" {\r\n";
            for (const InferredField& f : c.fields) {
                out += L"  " + (IsPlainIdentifier(f.key) ? f.key : JsonQuote(f.key)) + (f.optional ? L"?" : L"") + L": " + TypeName(f.type, language) + L";\r\n";
            }
            out += L"}\r\n";
            break;
        case kCodeGo:
            out += L"type " + c.name + L" struct {\r\n";
            for (const InferredField& f : c.fields) {
                out += L"\t" + GoFieldName(f.key) + L" " + TypeName(f.type, language) + L" `json:\"" + f.key + (f.optional ? L",omitempty" : L"") + L"\"`\r\n";
            }
            out += L"}\r\n";
            break;
        case kCodeJava:
            out += L"public class " + c.name + L" {\r\n";
            for (const InferredField& f : c.fields) {
                const std::wstring field = ApplyNamingStyle(SplitIdentifierWords(f.key), kNameCamel);
                if (field != f.key) out += L"    @JsonProperty(\"" + f.key + L"\")\r\n";
                out += L"    private " + TypeName(f.type, language) + L" " + (field.empty() ? L"value" : field) + L";\r\n";
            }
            out += L"    // getter / setter 可用 IDE 生成，或在类上加 Lombok @Data\r\n}\r\n";
            break;
        case kCodeCSharp:
            out += L"public class " + c.name + L"\r\n{\r\n";
            for (const InferredField& f : c.fields) {
                out += L"    [JsonPropertyName(\"" + f.key + L"\")]\r\n";
                out += L"    public " + TypeName(f.type, language) + L" " + PascalName(f.key) + L" { get; set; }\r\n";
            }
            out += L"}\r\n";
            break;
        case kCodePython:
            out += L"@dataclass\r\nclass " + c.name + L":\r\n";
            if (c.fields.empty()) out += L"    pass\r\n";
            for (const bool optionalPass : {false, true}) {  // fields with a default must come last
                for (const InferredField& f : c.fields) {
                    if (f.optional != optionalPass) continue;
                    std::wstring field = ApplyNamingStyle(SplitIdentifierWords(f.key), kNameSnake);
                    if (field.empty() || iswdigit(field[0])) field = L"f_" + field;
                    std::wstring type = TypeName(f.type, language);
                    if (f.optional && type.rfind(L"Optional[", 0) != 0 && type != L"Any") type = L"Optional[" + type + L"]";
                    out += L"    " + field + L": " + type + (f.optional ? L" = None" : L"") + L"\r\n";
                }
            }
            break;
        default: break;
        }
    }
    while (!out.empty() && (out.back() == L'\n' || out.back() == L'\r')) out.pop_back();
    return out;
}

void RunCodeGenTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    if (ToolTrim(input).empty()) { status = L"输入或选中一段 JSON（接口返回的示例数据即可）"; return; }
    DataValue value;
    if (!ReadJsonForTool(input, value, status)) return;
    TypeInferrer inferrer;
    DataValue root = value;
    if (root.type == DataValue::Array) {
        // A top-level array: describe its items.
        const InferredType type = inferrer.Infer(root, L"Root");
        if (inferrer.classes.empty()) { status = L"顶层数组里没有对象，无需生成类型"; return; }
        (void)type;
    } else if (root.type == DataValue::Object) {
        inferrer.Infer(root, L"Root");
    } else {
        status = L"需要 JSON 对象或对象数组";
        return;
    }
    const int language = std::clamp(action, 0, kCodeLanguageCount - 1);
    output = GenerateCode(inferrer.classes, language);
    status = L"生成了 " + std::to_wstring(inferrer.classes.size()) + L" 个类型；数组中各对象的字段已合并，缺少的字段标为可选";
}


// ===========================================================================
// Second batch: encryption, HMAC, CRC32, Base32 / Base58, cron, escaping,
// passwords, Chinese amounts and Data URIs.
// ===========================================================================

// ---- Bytes <-> text ----------------------------------------------------------------------

std::wstring BytesToHex(const std::string& bytes, bool upper = false) {
    const wchar_t* digits = upper ? L"0123456789ABCDEF" : L"0123456789abcdef";
    std::wstring out;
    out.reserve(bytes.size() * 2);
    for (const unsigned char b : bytes) { out += digits[b >> 4]; out += digits[b & 15]; }
    return out;
}

bool HexToBytes(std::wstring text, std::string& bytes) {
    text.erase(std::remove_if(text.begin(), text.end(), [](wchar_t c) { return iswspace(c) || c == L':' || c == L'-'; }), text.end());
    if (ToolLower(text).rfind(L"0x", 0) == 0) text.erase(0, 2);
    if (text.empty() || text.size() % 2 || !std::all_of(text.begin(), text.end(), [](wchar_t c) { return iswxdigit(c); })) return false;
    bytes.clear();
    for (size_t i = 0; i < text.size(); i += 2) bytes += static_cast<char>(DigitValue(text[i]) * 16 + DigitValue(text[i + 1]));
    return true;
}

std::wstring BytesToBase64(const std::string& bytes) {
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::wstring out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    for (size_t i = 0; i < bytes.size(); i += 3) {
        const uint32_t n = (static_cast<unsigned char>(bytes[i]) << 16) | (i + 1 < bytes.size() ? static_cast<unsigned char>(bytes[i + 1]) << 8 : 0) |
                           (i + 2 < bytes.size() ? static_cast<unsigned char>(bytes[i + 2]) : 0);
        out += static_cast<wchar_t>(table[(n >> 18) & 63]);
        out += static_cast<wchar_t>(table[(n >> 12) & 63]);
        out += i + 1 < bytes.size() ? static_cast<wchar_t>(table[(n >> 6) & 63]) : L'=';
        out += i + 2 < bytes.size() ? static_cast<wchar_t>(table[n & 63]) : L'=';
    }
    return out;
}

bool Base64ToBytes(const std::wstring& text, std::string& bytes) {
    bytes.clear();
    uint32_t buffer = 0;
    int bits = 0, count = 0;
    for (const wchar_t c : text) {
        int value;
        if (c >= L'A' && c <= L'Z') value = c - L'A';
        else if (c >= L'a' && c <= L'z') value = c - L'a' + 26;
        else if (c >= L'0' && c <= L'9') value = c - L'0' + 52;
        else if (c == L'+' || c == L'-') value = 62;
        else if (c == L'/' || c == L'_') value = 63;
        else if (c == L'=' || iswspace(c)) continue;
        else return false;
        buffer = (buffer << 6) | static_cast<uint32_t>(value);
        bits += 6;
        ++count;
        if (bits >= 8) { bits -= 8; bytes += static_cast<char>((buffer >> bits) & 0xFF); }
    }
    return count > 0;
}

// Text shown for decrypted / decoded bytes: UTF-8 when it is, else hex.
std::wstring BytesForDisplay(const std::string& bytes, bool& wasText) {
    wasText = bytes.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0) > 0;
    if (wasText && bytes.find('\0') != std::string::npos) wasText = false;
    return wasText ? Utf8ToWide(bytes) : BytesToHex(bytes);
}

// A key / IV field: "hex:..." or "0x..." is hex, anything else is UTF-8 text.
std::string KeyBytes(const std::wstring& text, bool& isHex) {
    std::string bytes;
    const std::wstring lower = ToolLower(ToolTrim(text));
    isHex = false;
    if ((lower.rfind(L"hex:", 0) == 0 && HexToBytes(ToolTrim(text).substr(4), bytes)) || (lower.rfind(L"0x", 0) == 0 && HexToBytes(ToolTrim(text), bytes))) {
        isHex = true;
        return bytes;
    }
    return WideToUtf8(text);
}

// ---- AES / DES / 3DES (Windows CNG) ------------------------------------------------------

enum CryptoAction { kCryptoAesEncrypt, kCryptoAesDecrypt, kCryptoDesEncrypt, kCryptoDesDecrypt, kCrypto3DesEncrypt, kCrypto3DesDecrypt, kCryptoActionCount };
const wchar_t* const kCryptoActionNames[kCryptoActionCount] = {L"AES 加密", L"AES 解密", L"DES 加密", L"DES 解密", L"3DES 加密", L"3DES 解密"};

bool CngCipher(const wchar_t* algorithm, bool cbc, const std::string& key, std::string iv, const std::string& data, bool encrypt,
    std::string& result, std::wstring& error) {
    BCRYPT_ALG_HANDLE provider = nullptr;
    BCRYPT_KEY_HANDLE handle = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&provider, algorithm, nullptr, 0) != 0) { error = L"系统不支持该算法"; return false; }
    const wchar_t* mode = cbc ? BCRYPT_CHAIN_MODE_CBC : BCRYPT_CHAIN_MODE_ECB;
    BCryptSetProperty(provider, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(mode)),
        static_cast<ULONG>((wcslen(mode) + 1) * sizeof(wchar_t)), 0);
    DWORD blockLength = 0, got = 0;
    BCryptGetProperty(provider, BCRYPT_BLOCK_LENGTH, reinterpret_cast<PUCHAR>(&blockLength), sizeof(blockLength), &got, 0);
    if (BCryptGenerateSymmetricKey(provider, &handle, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(key.data())),
            static_cast<ULONG>(key.size()), 0) != 0) {
        error = L"密钥长度不对";
    } else if (cbc && iv.size() != blockLength) {
        error = L"IV 必须是 " + std::to_wstring(blockLength) + L" 字节（现在是 " + std::to_wstring(iv.size()) + L" 字节）";
    } else {
        const ULONG ivSize = cbc ? static_cast<ULONG>(iv.size()) : 0;
        std::string ivCopy = iv;  // CNG updates the IV buffer
        ULONG size = 0;
        const auto run = [&](PUCHAR out, ULONG outSize, ULONG* written) {
            std::string ivRun = ivCopy;
            return encrypt
                ? BCryptEncrypt(handle, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), nullptr,
                      cbc ? reinterpret_cast<PUCHAR>(ivRun.data()) : nullptr, ivSize, out, outSize, written, BCRYPT_BLOCK_PADDING)
                : BCryptDecrypt(handle, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), nullptr,
                      cbc ? reinterpret_cast<PUCHAR>(ivRun.data()) : nullptr, ivSize, out, outSize, written, BCRYPT_BLOCK_PADDING);
        };
        if (run(nullptr, 0, &size) == 0) {
            result.assign(size, '\0');
            if (run(reinterpret_cast<PUCHAR>(result.data()), size, &size) == 0) {
                result.resize(size);
                ok = true;
            } else {
                error = encrypt ? L"加密失败" : L"解密失败：密钥、IV 或模式不对，或密文不完整";
            }
        } else {
            error = encrypt ? L"加密失败" : L"解密失败：密文长度不是分组长度的整数倍";
        }
    }
    if (handle) BCryptDestroyKey(handle);
    BCryptCloseAlgorithmProvider(provider, 0);
    return ok;
}

// key / iv are the toolbox's two extra fields. No IV = ECB, IV = CBC; PKCS7 padding.
void RunCryptoTool(const std::wstring& input, int action, const std::wstring& keyText, const std::wstring& ivText,
    std::wstring& output, std::wstring& status) {
    const bool encrypt = action % 2 == 0;
    const int family = action / 2;  // 0 AES, 1 DES, 2 3DES
    const wchar_t* algorithm = family == 0 ? BCRYPT_AES_ALGORITHM : family == 1 ? BCRYPT_DES_ALGORITHM : BCRYPT_3DES_ALGORITHM;
    const std::wstring name = family == 0 ? L"AES" : family == 1 ? L"DES" : L"3DES";
    if (keyText.empty()) {
        status = family == 0 ? L"填写密钥：16 / 24 / 32 个字符（AES-128 / 192 / 256），或 hex: 开头的十六进制"
               : family == 1 ? L"填写密钥：8 个字符，或 hex: 开头的十六进制" : L"填写密钥：24 个字符，或 hex: 开头的十六进制";
        return;
    }
    if (ToolTrim(input).empty()) { status = encrypt ? L"输入要加密的文字" : L"输入密文（Base64 或十六进制）"; return; }
    bool keyHex = false, ivHex = false;
    const std::string key = KeyBytes(keyText, keyHex);
    const std::string iv = ToolTrim(ivText).empty() ? std::string() : KeyBytes(ivText, ivHex);
    const bool keyOk = family == 0 ? (key.size() == 16 || key.size() == 24 || key.size() == 32) : family == 1 ? key.size() == 8 : (key.size() == 24 || key.size() == 16);
    if (!keyOk) {
        status = name + L" 密钥长度不对：现在是 " + std::to_wstring(key.size()) + L" 字节，需要 " +
                 (family == 0 ? L"16 / 24 / 32" : family == 1 ? L"8" : L"16 / 24") + L" 字节";
        return;
    }
    std::string data, result;
    std::wstring error, cipherFormat;
    if (encrypt) {
        data = WideToUtf8(input);
    } else {
        const std::wstring trimmed = ToolTrim(input);
        if (HexToBytes(trimmed, data)) cipherFormat = L"十六进制";
        else if (Base64ToBytes(trimmed, data)) cipherFormat = L"Base64";
        else { status = L"密文既不是 Base64 也不是十六进制"; return; }
    }
    if (!CngCipher(algorithm, !iv.empty(), key, iv, data, encrypt, result, error)) { status = error; return; }
    const std::wstring mode = (iv.empty() ? L"ECB" : L"CBC") + std::wstring(L"，PKCS7 填充，密钥 ") + std::to_wstring(key.size() * 8) + L" 位";
    if (encrypt) {
        output = L"Base64：\r\n" + BytesToBase64(result) + L"\r\n\r\n十六进制：\r\n" + BytesToHex(result);
        status = name + L" 已加密（" + mode + L"）";
    } else {
        bool text = false;
        output = BytesForDisplay(result, text);
        status = name + L" 已解密（" + mode + L"，密文按" + cipherFormat + L"识别）" + (text ? L"" : L"，结果不是文本，显示为十六进制");
    }
}

// ---- HMAC --------------------------------------------------------------------------------

enum HmacAction { kHmacSha256, kHmacSha1, kHmacSha512, kHmacSha384, kHmacMd5, kHmacActionCount };
const wchar_t* const kHmacActionNames[kHmacActionCount] = {L"HMAC-SHA256", L"HMAC-SHA1", L"HMAC-SHA512", L"HMAC-SHA384", L"HMAC-MD5"};

bool CngHmac(const wchar_t* algorithm, const std::string& key, const std::string& data, std::string& digest) {
    BCRYPT_ALG_HANDLE provider = nullptr;
    if (BCryptOpenAlgorithmProvider(&provider, algorithm, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) return false;
    DWORD length = 0, got = 0;
    BCryptGetProperty(provider, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&length), sizeof(length), &got, 0);
    digest.assign(length, '\0');
    const NTSTATUS status = BCryptHash(provider, reinterpret_cast<PUCHAR>(const_cast<char*>(key.data())), static_cast<ULONG>(key.size()),
        reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), reinterpret_cast<PUCHAR>(digest.data()), length);
    BCryptCloseAlgorithmProvider(provider, 0);
    return status == 0;
}

void RunHmacTool(const std::wstring& input, int action, const std::wstring& keyText, std::wstring& output, std::wstring& status) {
    static const wchar_t* const algorithms[kHmacActionCount] = {BCRYPT_SHA256_ALGORITHM, BCRYPT_SHA1_ALGORITHM, BCRYPT_SHA512_ALGORITHM,
        BCRYPT_SHA384_ALGORITHM, BCRYPT_MD5_ALGORITHM};
    if (keyText.empty()) { status = L"填写密钥（UTF-8 文本，或 hex: 开头的十六进制）"; return; }
    bool keyHex = false;
    const std::string key = KeyBytes(keyText, keyHex);
    const std::string data = WideToUtf8(input);
    std::string digest;
    if (!CngHmac(algorithms[std::clamp(action, 0, kHmacActionCount - 1)], key, data, digest)) { status = L"计算失败"; return; }
    output = L"十六进制（小写）：\r\n" + BytesToHex(digest) + L"\r\n\r\n十六进制（大写）：\r\n" + BytesToHex(digest, true) + L"\r\n\r\nBase64：\r\n" + BytesToBase64(digest);
    status = std::wstring(kHmacActionNames[std::clamp(action, 0, kHmacActionCount - 1)]) + L"，消息 " + std::to_wstring(data.size()) +
             L" 字节（UTF-8），密钥 " + std::to_wstring(key.size()) + L" 字节";
}

// ---- CRC32 -------------------------------------------------------------------------------

uint32_t Crc32(const std::string& bytes) {
    static uint32_t table[256] = {};
    if (!table[1]) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (const unsigned char b : bytes) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

// ---- Base32 / Base58 ---------------------------------------------------------------------

enum BaseNAction { kBase32Encode, kBase32Decode, kBase58Encode, kBase58Decode, kBaseNActionCount };
const wchar_t* const kBaseNActionNames[kBaseNActionCount] = {L"Base32 编码", L"Base32 解码", L"Base58 编码", L"Base58 解码"};

std::wstring Base32Encode(const std::string& bytes) {
    static const wchar_t* alphabet = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
    std::wstring out;
    uint64_t buffer = 0;
    int bits = 0;
    for (const unsigned char b : bytes) {
        buffer = (buffer << 8) | b;
        bits += 8;
        while (bits >= 5) { bits -= 5; out += alphabet[(buffer >> bits) & 31]; }
    }
    if (bits > 0) out += alphabet[(buffer << (5 - bits)) & 31];
    while (out.size() % 8) out += L'=';
    return out;
}

bool Base32Decode(const std::wstring& text, std::string& bytes) {
    bytes.clear();
    uint64_t buffer = 0;
    int bits = 0, count = 0;
    for (wchar_t c : text) {
        if (c == L'=' || iswspace(c) || c == L'-') continue;
        c = static_cast<wchar_t>(towupper(c));
        int value;
        if (c >= L'A' && c <= L'Z') value = c - L'A';
        else if (c >= L'2' && c <= L'7') value = c - L'2' + 26;
        else return false;
        buffer = (buffer << 5) | static_cast<uint64_t>(value);
        bits += 5;
        ++count;
        if (bits >= 8) { bits -= 8; bytes += static_cast<char>((buffer >> bits) & 0xFF); }
    }
    return count > 0;
}

const wchar_t* const kBase58Alphabet = L"123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";

std::wstring Base58Encode(const std::string& bytes) {
    size_t zeros = 0;
    while (zeros < bytes.size() && bytes[zeros] == 0) ++zeros;
    std::vector<unsigned char> digits;  // base 58, little-endian
    for (size_t i = zeros; i < bytes.size(); ++i) {
        uint32_t carry = static_cast<unsigned char>(bytes[i]);
        for (unsigned char& d : digits) { carry += static_cast<uint32_t>(d) << 8; d = static_cast<unsigned char>(carry % 58); carry /= 58; }
        while (carry) { digits.push_back(static_cast<unsigned char>(carry % 58)); carry /= 58; }
    }
    std::wstring out(zeros, L'1');
    for (size_t i = digits.size(); i-- > 0;) out += kBase58Alphabet[digits[i]];
    return out;
}

bool Base58Decode(const std::wstring& text, std::string& bytes) {
    const std::wstring trimmed = ToolTrim(text);
    if (trimmed.empty()) return false;
    size_t zeros = 0;
    while (zeros < trimmed.size() && trimmed[zeros] == L'1') ++zeros;
    std::vector<unsigned char> digits;  // base 256, little-endian
    for (size_t i = zeros; i < trimmed.size(); ++i) {
        const wchar_t* at = wcschr(kBase58Alphabet, trimmed[i]);
        if (!at || !*at) return false;
        uint32_t carry = static_cast<uint32_t>(at - kBase58Alphabet);
        for (unsigned char& d : digits) { carry += static_cast<uint32_t>(d) * 58; d = static_cast<unsigned char>(carry & 0xFF); carry >>= 8; }
        while (carry) { digits.push_back(static_cast<unsigned char>(carry & 0xFF)); carry >>= 8; }
    }
    bytes.assign(zeros, '\0');
    for (size_t i = digits.size(); i-- > 0;) bytes += static_cast<char>(digits[i]);
    return true;
}

void RunBaseNTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    if (input.empty()) { status = L"输入文字（编码）或编码结果（解码），按 UTF-8 处理"; return; }
    std::string bytes;
    switch (action) {
    case kBase32Encode: output = Base32Encode(WideToUtf8(input)); status = L"RFC 4648 Base32"; return;
    case kBase58Encode: output = Base58Encode(WideToUtf8(input)); status = L"Base58（比特币字母表）"; return;
    case kBase32Decode:
    case kBase58Decode: {
        const bool ok = action == kBase32Decode ? Base32Decode(input, bytes) : Base58Decode(input, bytes);
        if (!ok) { status = action == kBase32Decode ? L"不是有效的 Base32" : L"不是有效的 Base58"; return; }
        bool text = false;
        output = BytesForDisplay(bytes, text);
        status = L"解码出 " + std::to_wstring(bytes.size()) + L" 字节" + (text ? L"" : L"，不是 UTF-8 文本，显示为十六进制");
        return;
    }
    default: return;
    }
}

// ---- Cron --------------------------------------------------------------------------------

struct CronField {
    std::vector<bool> allowed;
    bool any = true;        // "*" or "?"
    bool lastDay = false;   // L in day of month
    int nthWeekday = 0;     // 2#3 -> weekday 2, nth 3
    int nth = 0;
    int lastWeekday = -1;   // 5L -> last Friday
    std::wstring text;
};

bool ParseCronField(std::wstring text, int low, int high, const std::vector<std::wstring>& names, bool weekday, CronField& field, std::wstring& error) {
    field.text = text;
    field.allowed.assign(static_cast<size_t>(high) + 2, false);
    text = ToolUpper(text);
    for (size_t i = 0; i < names.size(); ++i) {
        for (size_t at; (at = text.find(names[i])) != std::wstring::npos;) text.replace(at, names[i].size(), std::to_wstring(low + static_cast<int>(i)));
    }
    if (text == L"*" || text == L"?") {
        std::fill(field.allowed.begin() + low, field.allowed.begin() + high + 1, true);
        if (weekday) field.allowed[7] = true;
        return true;
    }
    field.any = false;
    if (text == L"L" && !weekday) { field.lastDay = true; return true; }
    if (weekday && text.find(L'#') != std::wstring::npos) {
        field.nthWeekday = _wtoi(text.c_str()) % 7;
        field.nth = _wtoi(text.substr(text.find(L'#') + 1).c_str());
        if (field.nth < 1 || field.nth > 5) { error = L"“#”后应为 1 到 5"; return false; }
        return true;
    }
    if (weekday && text.size() >= 2 && text.back() == L'L') { field.lastWeekday = _wtoi(text.c_str()) % 7; return true; }
    if (text.find(L'W') != std::wstring::npos || text.find(L'L') != std::wstring::npos) { error = L"暂不支持 " + field.text; return false; }
    std::wistringstream parts(text);
    for (std::wstring part; std::getline(parts, part, L',');) {
        int step = 1;
        const size_t slash = part.find(L'/');
        if (slash != std::wstring::npos) { step = _wtoi(part.substr(slash + 1).c_str()); part = part.substr(0, slash); }
        int from = low, to = high;
        if (part != L"*" && part != L"?") {
            const size_t dash = part.find(L'-');
            if (part.empty() || !iswdigit(part[0])) { error = L"无法识别“" + field.text + L"”"; return false; }
            from = _wtoi(part.c_str());
            to = dash == std::wstring::npos ? (slash == std::wstring::npos ? from : high) : _wtoi(part.substr(dash + 1).c_str());
        }
        const int max = weekday ? 7 : high;
        if (step < 1 || from < low || to > max || from > to) { error = L"“" + field.text + L"”超出范围 " + std::to_wstring(low) + L"-" + std::to_wstring(high); return false; }
        for (int v = from; v <= to; v += step) field.allowed[static_cast<size_t>(v)] = true;
    }
    if (weekday && field.allowed[7]) field.allowed[0] = true;  // 7 = Sunday
    return true;
}

std::wstring DescribeCronField(const CronField& field, const wchar_t* unit, const std::vector<std::wstring>& labels = {}) {
    const std::wstring& t = field.text;
    const auto label = [&](const std::wstring& v) {
        const int n = _wtoi(v.c_str());
        return !labels.empty() && n >= 0 && n < static_cast<int>(labels.size()) && iswdigit(v[0]) ? labels[static_cast<size_t>(n)] : v + unit;
    };
    if (t.find(L'/') != std::wstring::npos) {
        const std::wstring start = t.substr(0, t.find(L'/'));
        return L"每 " + t.substr(t.find(L'/') + 1) + L" " + unit + (start == L"*" || start == L"0" ? L"" : L"（从 " + label(start) + L" 起）");
    }
    if (t.find(L'-') != std::wstring::npos && t.find(L',') == std::wstring::npos)
        return label(t.substr(0, t.find(L'-'))) + L" 至 " + label(t.substr(t.find(L'-') + 1));
    std::wstring out;
    std::wistringstream parts(t);
    for (std::wstring part; std::getline(parts, part, L',');) out += (out.empty() ? L"" : L"、") + label(part);
    return out;
}

void RunCronTool(const std::wstring& input, std::wstring& output, std::wstring& status) {
    std::vector<std::wstring> parts;
    std::wistringstream stream(ToolTrim(input));
    for (std::wstring part; stream >> part;) parts.push_back(part);
    if (parts.empty()) { status = L"输入 cron 表达式，如 0 9 * * 1-5（5 段：分 时 日 月 周），或 6 / 7 段（带秒、年）"; return; }
    if (parts.size() == 1 && parts[0][0] == L'@') {
        static const std::unordered_map<std::wstring, std::wstring> macros = {{L"@yearly", L"0 0 1 1 *"}, {L"@annually", L"0 0 1 1 *"},
            {L"@monthly", L"0 0 1 * *"}, {L"@weekly", L"0 0 * * 0"}, {L"@daily", L"0 0 * * *"}, {L"@midnight", L"0 0 * * *"}, {L"@hourly", L"0 * * * *"}};
        const auto it = macros.find(ToolLower(parts[0]));
        if (it == macros.end()) { status = L"无法识别 " + parts[0]; return; }
        RunCronTool(it->second, output, status);
        return;
    }
    if (parts.size() < 5 || parts.size() > 7) { status = L"应为 5、6 或 7 段，现在是 " + std::to_wstring(parts.size()) + L" 段"; return; }
    const bool seconds = parts.size() >= 6;
    if (!seconds) parts.insert(parts.begin(), L"0");
    if (parts.size() == 6) parts.push_back(L"*");
    static const std::vector<std::wstring> months = {L"", L"JAN", L"FEB", L"MAR", L"APR", L"MAY", L"JUN", L"JUL", L"AUG", L"SEP", L"OCT", L"NOV", L"DEC"};
    static const std::vector<std::wstring> days = {L"SUN", L"MON", L"TUE", L"WED", L"THU", L"FRI", L"SAT"};
    static const std::vector<std::wstring> weekLabels = {L"周日", L"周一", L"周二", L"周三", L"周四", L"周五", L"周六", L"周日"};
    CronField sec, minute, hour, dom, month, dow;
    std::wstring error;
    // Quartz counts weekdays 1-7 from Sunday when there are seconds; plain cron 0-6.
    std::wstring dowText = parts[5];
    if (seconds && dowText != L"*" && dowText != L"?") {
        std::wstring shifted;
        for (size_t i = 0; i < dowText.size(); ++i) {
            if (iswdigit(dowText[i]) && (i == 0 || dowText[i - 1] != L'#')) shifted += static_cast<wchar_t>(L'0' + (dowText[i] - L'0' + 6) % 7);
            else shifted += dowText[i];
        }
        dowText = shifted;
    }
    if (!ParseCronField(parts[0], 0, 59, {}, false, sec, error) || !ParseCronField(parts[1], 0, 59, {}, false, minute, error) ||
        !ParseCronField(parts[2], 0, 23, {}, false, hour, error) || !ParseCronField(parts[3], 1, 31, {}, false, dom, error) ||
        !ParseCronField(parts[4], 1, 12, std::vector<std::wstring>(months.begin() + 1, months.end()), false, month, error) ||
        !ParseCronField(dowText, 0, 6, days, true, dow, error)) {
        status = error;
        return;
    }
    // Description.
    std::wstring when;
    if (!month.any) when += DescribeCronField(month, L"月") + L" ";
    if (dom.lastDay) when += L"每月最后一天 ";
    else if (!dom.any) when += L"每月 " + DescribeCronField(dom, L"日") + L" ";
    if (dow.nth) when += L"每月第 " + std::to_wstring(dow.nth) + L" 个" + weekLabels[static_cast<size_t>(dow.nthWeekday)] + L" ";
    else if (dow.lastWeekday >= 0) when += L"每月最后一个" + weekLabels[static_cast<size_t>(dow.lastWeekday)] + L" ";
    else if (!dow.any) when += DescribeCronField(dow, L"", weekLabels) + L" ";
    if (when.empty()) when = L"每天 ";
    const bool fixedTime = hour.text.find_first_of(L"*/,-") == std::wstring::npos && minute.text.find_first_of(L"*/,-") == std::wstring::npos &&
                           sec.text.find_first_of(L"*/,-") == std::wstring::npos;
    if (fixedTime) {
        wchar_t time[32]{};
        swprintf_s(time, seconds && _wtoi(sec.text.c_str()) ? L"%02d:%02d:%02d" : L"%02d:%02d", _wtoi(hour.text.c_str()), _wtoi(minute.text.c_str()), _wtoi(sec.text.c_str()));
        when += time;
    } else {
        when += hour.any ? L"每小时" : DescribeCronField(hour, L"点");
        when += minute.any ? L" 每分钟" : L" " + DescribeCronField(minute, L"分");
        if (seconds) when += sec.any ? L" 每秒" : (sec.text == L"0" ? L"" : L" " + DescribeCronField(sec, L"秒"));
    }
    output = L"含义：" + when + L"\r\n";
    if (!parts[6].empty() && parts[6] != L"*") output += L"年份：" + parts[6] + L"（下次运行时间未考虑年份限制）\r\n";
    output += L"\r\n接下来 5 次运行：\r\n";
    // Next runs, from now.
    SYSTEMTIME now{};
    GetLocalTime(&now);
    std::tm day{};
    day.tm_year = now.wYear - 1900;
    day.tm_mon = now.wMonth - 1;
    day.tm_mday = now.wDay;
    day.tm_hour = 12;
    int found = 0;
    static const wchar_t* weekNames[] = {L"日", L"一", L"二", L"三", L"四", L"五", L"六"};
    for (int offset = 0; offset < 366 * 8 && found < 5; ++offset) {
        std::tm d = day;
        d.tm_mday += offset;
        std::mktime(&d);
        const int y = d.tm_year + 1900, m = d.tm_mon + 1, dd = d.tm_mday, w = d.tm_wday;
        if (!month.allowed[static_cast<size_t>(m)]) continue;
        std::tm next = d;
        next.tm_mday += 1;
        std::mktime(&next);
        const bool isLastDay = next.tm_mday == 1;
        bool domMatch = dom.lastDay ? isLastDay : dom.allowed[static_cast<size_t>(dd)];
        bool dowMatch = dow.nth ? (w == dow.nthWeekday && (dd - 1) / 7 + 1 == dow.nth)
                      : dow.lastWeekday >= 0 ? (w == dow.lastWeekday && [&] { std::tm later = d; later.tm_mday += 7; std::mktime(&later); return later.tm_mon != d.tm_mon; }())
                      : dow.allowed[static_cast<size_t>(w)];
        const bool domRestricted = !dom.any, dowRestricted = !dow.any;
        const bool dayMatch = domRestricted && dowRestricted ? (domMatch || dowMatch) : domRestricted ? domMatch : dowRestricted ? dowMatch : true;
        if (!dayMatch) continue;
        for (int h = 0; h < 24 && found < 5; ++h) {
            if (!hour.allowed[static_cast<size_t>(h)]) continue;
            for (int mi = 0; mi < 60 && found < 5; ++mi) {
                if (!minute.allowed[static_cast<size_t>(mi)]) continue;
                for (int s = 0; s < 60 && found < 5; ++s) {
                    if (!sec.allowed[static_cast<size_t>(s)]) continue;
                    if (offset == 0 && (h < now.wHour || (h == now.wHour && (mi < now.wMinute || (mi == now.wMinute && s <= now.wSecond))))) continue;
                    wchar_t line[64]{};
                    swprintf_s(line, L"%04d-%02d-%02d %02d:%02d:%02d  星期%s\r\n", y, m, dd, h, mi, s, weekNames[w]);
                    output += line;
                    ++found;
                }
            }
        }
    }
    if (!found) output += L"（未来 8 年内没有匹配的时间）\r\n";
    while (!output.empty() && (output.back() == L'\n' || output.back() == L'\r')) output.pop_back();
    status = seconds ? L"按 Quartz / Spring 格式解析（秒 分 时 日 月 周 [年]，周 1 = 周日）" : L"按 Linux crontab 格式解析（分 时 日 月 周，周 0 = 周日）";
}

// ---- String escaping ---------------------------------------------------------------------

enum EscapeAction { kEscJson, kUnescJson, kEscC, kUnescC, kEscRegex, kEscSql, kEscShell, kEscXml, kEscapeActionCount };
const wchar_t* const kEscapeActionNames[kEscapeActionCount] = {
    L"JSON 字符串转义", L"JSON 字符串还原", L"C / Java / JS 转义", L"C / Java / JS 还原", L"正则特殊字符转义", L"SQL 字符串转义（' → ''）",
    L"Shell 单引号包裹", L"XML 属性转义"};

std::wstring CUnescape(const std::wstring& text, bool& ok) {
    ok = true;
    std::wstring out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != L'\\' || i + 1 >= text.size()) { out += text[i]; continue; }
        const wchar_t e = text[++i];
        switch (e) {
        case L'n': out += L'\n'; break;
        case L'r': out += L'\r'; break;
        case L't': out += L'\t'; break;
        case L'b': out += L'\b'; break;
        case L'f': out += L'\f'; break;
        case L'v': out += L'\v'; break;
        case L'0': out += L'\0'; break;
        case L'u':
            if (i + 4 < text.size() && iswxdigit(text[i + 1]) && iswxdigit(text[i + 2]) && iswxdigit(text[i + 3]) && iswxdigit(text[i + 4])) {
                out += static_cast<wchar_t>(wcstoul(text.substr(i + 1, 4).c_str(), nullptr, 16));
                i += 4;
            } else {
                ok = false;
                out += L"\\u";
            }
            break;
        case L'x':
            if (i + 2 < text.size() && iswxdigit(text[i + 1]) && iswxdigit(text[i + 2])) {
                out += static_cast<wchar_t>(wcstoul(text.substr(i + 1, 2).c_str(), nullptr, 16));
                i += 2;
            } else {
                ok = false;
                out += L"\\x";
            }
            break;
        default: out += e; break;  // \" \' \\ \/
        }
    }
    return out;
}

void RunEscapeTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    if (input.empty()) { status = L"输入要转义或还原的文字"; return; }
    std::wstring text = input;
    bool ok = true;
    switch (action) {
    case kEscJson: {
        std::wstring normalized;
        for (size_t i = 0; i < text.size(); ++i) { if (text[i] == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n') continue; normalized += text[i]; }
        output = JsonQuote(normalized);
        output = output.substr(1, output.size() - 2);
        status = L"可直接放进 JSON 的双引号中";
        break;
    }
    case kUnescJson:
    case kUnescC: {
        std::wstring body = ToolTrim(text);
        if (body.size() >= 2 && ((body.front() == L'"' && body.back() == L'"') || (body.front() == L'\'' && body.back() == L'\''))) body = body.substr(1, body.size() - 2);
        output = ToolJoin(ToolLines(CUnescape(body, ok)));
        status = ok ? L"已还原" : L"有无法识别的 \\u / \\x 转义，已原样保留";
        break;
    }
    case kEscC:
        for (size_t i = 0; i < text.size(); ++i) {
            const wchar_t c = text[i];
            if (c == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n') continue;
            switch (c) {
            case L'\\': output += L"\\\\"; break;
            case L'"': output += L"\\\""; break;
            case L'\'': output += L"\\'"; break;
            case L'\n': output += L"\\n"; break;
            case L'\r': output += L"\\r"; break;
            case L'\t': output += L"\\t"; break;
            default:
                if (c < 0x20) { wchar_t buffer[8]{}; swprintf_s(buffer, L"\\u%04X", static_cast<unsigned>(c)); output += buffer; }
                else output += c;
            }
        }
        status = L"单双引号、反斜杠和换行都已转义";
        break;
    case kEscRegex:
        for (const wchar_t c : text) { if (wcschr(L"\\^$.|?*+()[]{}/-", c) && c) output += L'\\'; output += c; }
        status = L"可作为正则中的普通文字匹配";
        break;
    case kEscSql:
        for (const wchar_t c : text) { output += c; if (c == L'\'') output += L'\''; }
        status = L"单引号已加倍，可放进 SQL 的 '...' 中（仍建议使用参数化查询）";
        break;
    case kEscShell:
        output = L"'";
        for (const wchar_t c : text) output += c == L'\'' ? std::wstring(L"'\\''") : std::wstring(1, c);
        output += L"'";
        status = L"适用于 bash / sh";
        break;
    case kEscXml:
        for (const wchar_t c : text) {
            switch (c) {
            case L'&': output += L"&amp;"; break;
            case L'<': output += L"&lt;"; break;
            case L'>': output += L"&gt;"; break;
            case L'"': output += L"&quot;"; break;
            case L'\'': output += L"&apos;"; break;
            default: output += c;
            }
        }
        status = L"& < > \" ' 已转义";
        break;
    default:
        break;
    }
}

// ---- Passwords ---------------------------------------------------------------------------

enum PasswordAction { kPwdStrong, kPwdAlnum, kPwdDigits, kPwdLowerDigits, kPwdHex, kPwdNoConfusing, kPasswordActionCount };
const wchar_t* const kPasswordActionNames[kPasswordActionCount] = {
    L"大小写字母 + 数字 + 符号", L"大小写字母 + 数字", L"仅数字", L"小写字母 + 数字", L"十六进制", L"去掉易混淆字符（0O1lI）"};

uint32_t SecureRandom(uint32_t bound) {
    // Rejection sampling: uniform in [0, bound).
    const uint32_t limit = 0xFFFFFFFFu - 0xFFFFFFFFu % bound;
    for (;;) {
        uint32_t value = 0;
        BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&value), sizeof(value), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        if (value < limit) return value % bound;
    }
}

void RunPasswordTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    std::wistringstream stream(input);
    int length = 16, count = 5;
    stream >> length >> count;
    if (ToolTrim(input).empty()) { length = 16; count = 5; }
    length = std::clamp(length, 4, 256);
    count = std::clamp(count, 1, 500);
    const std::wstring lower = L"abcdefghijklmnopqrstuvwxyz", upper = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ", digits = L"0123456789", symbols = L"!@#$%^&*-_=+?";
    std::vector<std::wstring> groups;
    switch (action) {
    case kPwdStrong: groups = {lower, upper, digits, symbols}; break;
    case kPwdAlnum: groups = {lower, upper, digits}; break;
    case kPwdDigits: groups = {digits}; break;
    case kPwdLowerDigits: groups = {lower, digits}; break;
    case kPwdHex: groups = {L"0123456789abcdef"}; break;
    default: groups = {L"abcdefghijkmnpqrstuvwxyz", L"ABCDEFGHJKLMNPQRSTUVWXYZ", L"23456789"}; break;
    }
    std::wstring all;
    for (const std::wstring& group : groups) all += group;
    for (int n = 0; n < count; ++n) {
        std::wstring password;
        // One character from each group first (so every kind appears), then any, then shuffled.
        for (const std::wstring& group : groups) if (static_cast<int>(password.size()) < length) password += group[SecureRandom(static_cast<uint32_t>(group.size()))];
        while (static_cast<int>(password.size()) < length) password += all[SecureRandom(static_cast<uint32_t>(all.size()))];
        for (size_t i = password.size(); i > 1; --i) std::swap(password[i - 1], password[SecureRandom(static_cast<uint32_t>(i))]);
        output += (n ? L"\r\n" : L"") + password;
    }
    const double bits = length * std::log2(static_cast<double>(all.size()));
    wchar_t text[160]{};
    swprintf_s(text, L"%d 个，每个 %d 位，约 %.0f 位熵（%s）。输入“长度 数量”可调整，如 20 10", count, length, bits,
        bits >= 80 ? L"很强" : bits >= 60 ? L"较强" : bits >= 40 ? L"一般" : L"偏弱");
    status = text;
}

// ---- Chinese amounts ---------------------------------------------------------------------

std::wstring ChineseSection(int value, const wchar_t* digits, const wchar_t* const* units) {
    std::wstring out;
    bool zero = false;
    for (int position = 3; position >= 0; --position) {
        const int divisor = position == 3 ? 1000 : position == 2 ? 100 : position == 1 ? 10 : 1;
        const int digit = value / divisor % 10;
        if (digit == 0) { zero = !out.empty(); continue; }
        if (zero) { out += digits[0]; zero = false; }
        out += digits[digit];
        out += units[position];
    }
    return out;
}

// 1234567 -> 壹佰贰拾叁万肆仟伍佰陆拾柒 (upper) / 一百二十三万四千五百六十七
std::wstring ChineseInteger(uint64_t value, bool upper) {
    const wchar_t* digits = upper ? L"零壹贰叁肆伍陆柒捌玖" : L"零一二三四五六七八九";
    const wchar_t* const units[] = {L"", upper ? L"拾" : L"十", upper ? L"佰" : L"百", upper ? L"仟" : L"千"};
    static const wchar_t* const sections[] = {L"", L"万", L"亿", L"万亿"};
    if (value == 0) return std::wstring(1, digits[0]);
    std::vector<int> parts;
    for (uint64_t v = value; v; v /= 10000) parts.push_back(static_cast<int>(v % 10000));
    std::wstring out;
    bool needZero = false;
    for (size_t i = parts.size(); i-- > 0;) {
        const int part = parts[i];
        if (part == 0) { needZero = !out.empty(); continue; }
        if (!out.empty() && (needZero || part < 1000)) out += digits[0];
        out += ChineseSection(part, digits, units) + sections[i];
        needZero = false;
    }
    if (!upper && out.rfind(L"一十", 0) == 0) out.erase(0, 1);  // 一十二 -> 十二
    return out;
}

void RunAmountTool(const std::wstring& input, std::wstring& output, std::wstring& status) {
    std::wstring text = ToolTrim(input);
    text.erase(std::remove_if(text.begin(), text.end(), [](wchar_t c) { return c == L',' || c == L'，' || c == L' ' || c == L'¥' || c == L'￥' || c == L'元'; }), text.end());
    if (text.empty()) { status = L"输入金额，如 1234.56（最多到万亿，两位小数）"; return; }
    const bool negative = text[0] == L'-';
    if (negative) text.erase(0, 1);
    const size_t dot = text.find(L'.');
    const std::wstring integerText = text.substr(0, dot), fractionText = dot == std::wstring::npos ? L"" : text.substr(dot + 1);
    if ((integerText.empty() && fractionText.empty()) || !std::all_of(integerText.begin(), integerText.end(), iswdigit) ||
        !std::all_of(fractionText.begin(), fractionText.end(), iswdigit)) {
        status = L"不是有效的数字";
        return;
    }
    if (integerText.size() > 16) { status = L"金额太大（最多 16 位整数）"; return; }
    const uint64_t integer = integerText.empty() ? 0 : _wcstoui64(integerText.c_str(), nullptr, 10);
    const int jiao = fractionText.size() > 0 ? fractionText[0] - L'0' : 0, fen = fractionText.size() > 1 ? fractionText[1] - L'0' : 0;
    const wchar_t* digits = L"零壹贰叁肆伍陆柒捌玖";
    std::wstring amount = negative ? L"负" : L"";
    if (integer > 0) amount += ChineseInteger(integer, true) + L"元";
    if (jiao == 0 && fen == 0) {
        amount += integer > 0 ? L"整" : L"零元整";
    } else {
        if (jiao > 0) amount += std::wstring(1, digits[jiao]) + L"角";
        else if (integer > 0) amount += L"零";
        if (fen > 0) amount += std::wstring(1, digits[fen]) + L"分";
        else amount += L"整";
    }
    std::wstring reading = (negative ? L"负" : L"") + ChineseInteger(integer, false);
    if (!fractionText.empty() && std::any_of(fractionText.begin(), fractionText.end(), [](wchar_t c) { return c != L'0'; })) {
        reading += L"点";
        for (const wchar_t c : fractionText) reading += L"零一二三四五六七八九"[c - L'0'];
    }
    output = PadLabel(L"金额大写", 12) + amount + L"\r\n" + PadLabel(L"中文读法", 12) + reading + L"\r\n" + PadLabel(L"大写数字", 12) + (negative ? L"负" : L"") + ChineseInteger(integer, true);
    status = fractionText.size() > 2 ? L"金额只取到分，多余的小数位已忽略" : L"按人民币金额规范书写";
}

// ---- Files as Data URIs ------------------------------------------------------------------

enum DataUriAction { kUriData, kUriBase64, kUriCss, kUriImg, kDataUriActionCount };
const wchar_t* const kDataUriActionNames[kDataUriActionCount] = {L"Data URI", L"仅 Base64", L"CSS background", L"<img> 标签"};

std::wstring MimeTypeFor(const std::string& bytes, const std::wstring& path) {
    const auto starts = [&](const char* magic, size_t size) { return bytes.size() >= size && std::memcmp(bytes.data(), magic, size) == 0; };
    if (starts("\x89PNG", 4)) return L"image/png";
    if (starts("\xFF\xD8\xFF", 3)) return L"image/jpeg";
    if (starts("GIF8", 4)) return L"image/gif";
    if (starts("RIFF", 4) && bytes.size() > 12 && std::memcmp(bytes.data() + 8, "WEBP", 4) == 0) return L"image/webp";
    if (starts("BM", 2)) return L"image/bmp";
    if (starts("\0\0\1\0", 4)) return L"image/x-icon";
    if (starts("%PDF", 4)) return L"application/pdf";
    const std::wstring extension = ToolLower(fs::path(path).extension().wstring());
    static const std::unordered_map<std::wstring, std::wstring> types = {{L".svg", L"image/svg+xml"}, {L".avif", L"image/avif"},
        {L".woff", L"font/woff"}, {L".woff2", L"font/woff2"}, {L".ttf", L"font/ttf"}, {L".otf", L"font/otf"}, {L".css", L"text/css"},
        {L".js", L"text/javascript"}, {L".json", L"application/json"}, {L".txt", L"text/plain"}, {L".html", L"text/html"},
        {L".mp3", L"audio/mpeg"}, {L".wav", L"audio/wav"}, {L".mp4", L"video/mp4"}};
    const auto it = types.find(extension);
    return it == types.end() ? L"application/octet-stream" : it->second;
}

void RunDataUriTool(const std::wstring& input, int action, std::wstring& output, std::wstring& status) {
    std::wstring path = ToolTrim(input);
    if (path.size() >= 2 && path.front() == L'"' && path.back() == L'"') path = path.substr(1, path.size() - 2);
    if (path.empty()) { status = L"点“选择文件”，或在上面输入文件路径"; return; }
    std::error_code error;
    const uintmax_t size = fs::file_size(path, error);
    if (error) { status = L"找不到文件：" + path; return; }
    if (size > (10u << 20)) { status = L"文件超过 10 MB，不适合做成 Data URI"; return; }
    std::string bytes;
    {
        std::ifstream file{fs::path(path), std::ios::binary};
        bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
    const std::wstring mime = MimeTypeFor(bytes, path);
    const std::wstring base64 = BytesToBase64(bytes);
    const std::wstring uri = L"data:" + mime + L";base64," + base64;
    switch (action) {
    case kUriBase64: output = base64; break;
    case kUriCss: output = L"background-image: url(\"" + uri + L"\");"; break;
    case kUriImg: output = L"<img src=\"" + uri + L"\" alt=\"" + fs::path(path).filename().wstring() + L"\">"; break;
    default: output = uri; break;
    }
    status = mime + L"，原文件 " + std::to_wstring(bytes.size()) + L" 字节，编码后 " + std::to_wstring(base64.size()) + L" 个字符（约增大 33%）";
}

// ---- Common regular expressions (for the regex test tool) --------------------------------

struct CommonRegex { const wchar_t* name; const wchar_t* pattern; };
const CommonRegex kCommonRegexes[] = {
    {L"手机号（中国大陆）", LR"(\b1[3-9]\d{9}\b)"},
    {L"邮箱", LR"([A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,})"},
    {L"身份证号（18 位）", LR"(\b[1-9]\d{5}(18|19|20)\d{2}(0[1-9]|1[0-2])(0[1-9]|[12]\d|3[01])\d{3}[\dXx]\b)"},
    {L"网址 URL", LR"(https?://[^\s"'<>]+)"},
    {L"IPv4 地址", LR"(\b((25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)\.){3}(25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)\b)"},
    {L"日期 YYYY-MM-DD", LR"(\b\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])\b)"},
    {L"时间 HH:MM(:SS)", LR"(\b([01]\d|2[0-3]):[0-5]\d(:[0-5]\d)?\b)"},
    {L"中文字符", LR"([\u4e00-\u9fa5]+)"},
    {L"邮政编码", LR"(\b[1-9]\d{5}\b)"},
    {L"QQ 号", LR"(\b[1-9]\d{4,10}\b)"},
    {L"车牌号", LR"([京津沪渝冀豫云辽黑湘皖鲁新苏浙赣鄂桂甘晋蒙陕吉闽贵粤青藏川宁琼][A-Z][A-HJ-NP-Z0-9]{4,5}[A-HJ-NP-Z0-9挂学警港澳])"},
    {L"十六进制颜色", LR"(#(?:[0-9a-fA-F]{3}){1,2}\b)"},
    {L"整数", LR"(-?\b\d+\b)"},
    {L"小数", LR"(-?\b\d+\.\d+\b)"},
    {L"空白行", LR"(^\s*$)"},
    {L"HTML 标签", LR"(<[^>]+>)"},
    {L"行首行尾空白", LR"(^[ \t]+|[ \t]+$)"},
    {L"用户名（字母开头 4-16 位）", LR"(\b[A-Za-z][A-Za-z0-9_]{3,15}\b)"},
};
constexpr int kCommonRegexCount = static_cast<int>(sizeof(kCommonRegexes) / sizeof(kCommonRegexes[0]));
