// ===========================================================================
// Regular expressions typed by the user.
//
// std::wregex speaks the ECMAScript 3 dialect: no lookbehind. Lookbehinds at
// the very start of a pattern - (?<=X)Y and (?<!X)Y, any number of them - are
// handled here: Y is the expression that matches, and each candidate match is
// kept only when the text before it ends (or does not end) with X. Matches,
// groups and replacements are therefore exactly those of Y.
// Other constructs std::wregex lacks get a readable error instead of
// "error_badrepeat".
// ===========================================================================

class UserRegexError : public std::regex_error {
public:
    explicit UserRegexError(std::wstring message)
        : std::regex_error(std::regex_constants::error_badrepeat), message_(std::move(message)), utf8_(WideToUtf8(message_)) {}
    const char* what() const noexcept override { return utf8_.c_str(); }
    const std::wstring& message() const { return message_; }

private:
    std::wstring message_;
    std::string utf8_;
};

// The ')' that closes the group opening at `open`, or npos.
size_t RegexGroupEnd(std::wstring_view pattern, size_t open) {
    int depth = 0;
    bool inClass = false;
    for (size_t i = open; i < pattern.size(); ++i) {
        const wchar_t c = pattern[i];
        if (c == L'\\') { ++i; continue; }
        if (inClass) { if (c == L']') inClass = false; continue; }
        if (c == L'[') { inClass = true; continue; }
        if (c == L'(') ++depth;
        else if (c == L')' && --depth == 0) return i;
    }
    return std::wstring_view::npos;
}

// Rejects what std::wregex can't do, with a message that says so. `alternation`
// is set when the pattern has a '|' outside any group.
void RegexCheckSupported(std::wstring_view pattern, bool& alternation) {
    alternation = false;
    int depth = 0;
    bool inClass = false;
    for (size_t i = 0; i < pattern.size(); ++i) {
        const wchar_t c = pattern[i];
        if (c == L'\\') { ++i; continue; }
        if (inClass) { if (c == L']') inClass = false; continue; }
        if (c == L'[') { inClass = true; continue; }
        if (c == L')') { if (depth > 0) --depth; continue; }
        if (c == L'|' && depth == 0) { alternation = true; continue; }
        if (c != L'(') continue;
        ++depth;
        if (i + 2 >= pattern.size() || pattern[i + 1] != L'?') continue;
        const wchar_t kind = pattern[i + 2];
        if (kind == L'<' && i + 3 < pattern.size() && (pattern[i + 3] == L'=' || pattern[i + 3] == L'!')) {
            throw UserRegexError(L"后行断言 (?<=…) / (?<!…) 只能写在表达式最前面（可以连写多个）");
        }
        if (kind == L'<' || kind == L'P') {
            throw UserRegexError(L"不支持命名分组 (?<名字>…)，请改用普通分组 (…)，替换时用 $1、$2 引用");
        }
        if (iswalpha(kind) || kind == L'-') {
            throw UserRegexError(L"不支持 (?i) 这类内联选项，大小写请用“区分大小写”选项控制");
        }
        if (kind == L'>') throw UserRegexError(L"不支持原子分组 (?>…)");
    }
}

class UserRegex {
public:
    using Iter = std::wstring::const_iterator;
    using Flags = std::regex_constants::syntax_option_type;
    using MatchFlags = std::regex_constants::match_flag_type;

    UserRegex() = default;
    // `before` and `after` wrap the matching part (after any lookbehinds),
    // e.g. "(?:" and ")$" to anchor it at the end.
    UserRegex(const std::wstring& pattern, Flags flags, std::wstring_view before = {}, std::wstring_view after = {}) {
        Assign(pattern, flags, before, after);
    }

    // Throws std::regex_error (or UserRegexError) when the pattern is invalid.
    void Assign(const std::wstring& pattern, Flags flags, std::wstring_view before = {}, std::wstring_view after = {}) {
        behind_.clear();
        size_t position = 0;
        while (pattern.compare(position, 4, L"(?<=") == 0 || pattern.compare(position, 4, L"(?<!") == 0) {
            const size_t close = RegexGroupEnd(pattern, position);
            if (close == std::wstring::npos) throw std::regex_error(std::regex_constants::error_paren);
            const std::wstring inner = pattern.substr(position + 4, close - position - 4);
            bool alternation = false;
            RegexCheckSupported(inner, alternation);
            // Must end exactly where the match starts: nothing may follow it.
            behind_.push_back(Behind{std::wregex(L"(?:" + inner + LR"()(?![\s\S]))", flags), pattern[position + 3] == L'!'});
            position = close + 1;
        }
        const std::wstring rest = pattern.substr(position);
        bool alternation = false;
        RegexCheckSupported(rest, alternation);
        if (!behind_.empty() && alternation) {
            throw UserRegexError(L"后行断言后面有 | 时，请把各分支用括号括起来，如 (?<=a)(?:b|c)");
        }
        main_ = std::wregex(std::wstring(before) + rest + std::wstring(after), flags);
    }

    bool HasLookbehind() const { return !behind_.empty(); }

    // The next match starting at or after `from` in [begin, end). `context`
    // false ignores the lookbehinds (the text before isn't available).
    bool Search(Iter begin, Iter end, Iter from, std::wsmatch& match,
        MatchFlags extra = std::regex_constants::match_default, bool context = true) const {
        for (;;) {
            MatchFlags flags = extra;
            if (from != begin) flags |= std::regex_constants::match_prev_avail;
            if (!std::regex_search(from, end, match, main_, flags)) return false;
            const Iter start = match[0].first;
            if (!context || BehindOk(begin, start)) return true;
            if ((extra & std::regex_constants::match_continuous) || start == end) return false;
            from = start + 1;
        }
    }

    bool Search(const std::wstring& text, std::wsmatch& match, MatchFlags extra = std::regex_constants::match_default) const {
        return Search(text.cbegin(), text.cend(), text.cbegin(), match, extra);
    }

    // Every match, like std::wsregex_iterator. `visit(match, offset)` returns
    // false to stop.
    template <class Visit>
    void ForEach(const std::wstring& text, Visit&& visit, bool context = true) const {
        const Iter begin = text.cbegin(), end = text.cend();
        Iter from = begin;
        bool afterEmpty = false;
        for (;;) {
            std::wsmatch match;
            bool found = false;
            if (afterEmpty) {
                // After an empty match, a non-empty one may still start here.
                found = Search(begin, end, from, match,
                    std::regex_constants::match_not_null | std::regex_constants::match_continuous, context);
                if (!found) {
                    if (from == end) return;
                    ++from;
                }
            }
            if (!found && !Search(begin, end, from, match, std::regex_constants::match_default, context)) return;
            if (!visit(static_cast<const std::wsmatch&>(match), static_cast<size_t>(match[0].first - begin))) return;
            from = match[0].second;
            afterEmpty = match[0].length() == 0;
        }
    }

    // Like std::regex_replace ($1, $&, ...).
    std::wstring Replace(const std::wstring& text, const std::wstring& format, bool firstOnly = false, size_t* count = nullptr) const {
        std::wstring result;
        size_t cursor = 0, replaced = 0;
        ForEach(text, [&](const std::wsmatch& match, size_t offset) {
            result.append(text, cursor, offset - cursor);
            result += match.format(format);
            cursor = offset + static_cast<size_t>(match[0].length());
            ++replaced;
            return !firstOnly;
        });
        result.append(text, cursor, std::wstring::npos);
        if (count) *count = replaced;
        return result;
    }

    // Replacement text for a segment that is known to be a match (its
    // surroundings, which the lookbehinds would look at, are not given).
    std::wstring ReplaceMatched(const std::wstring& segment, const std::wstring& format) const {
        return std::regex_replace(segment, main_, format,
            std::regex_constants::format_default | std::regex_constants::format_first_only);
    }

private:
    struct Behind {
        std::wregex expression;
        bool negative = false;
    };

    bool BehindOk(Iter begin, Iter at) const {
        // Lookbehinds are short in practice: only the last stretch is looked at.
        constexpr std::ptrdiff_t kWindow = 1000;
        const Iter windowStart = at - std::min<std::ptrdiff_t>(at - begin, kWindow);
        MatchFlags flags = std::regex_constants::match_default;
        if (windowStart != begin) flags |= std::regex_constants::match_prev_avail;
        for (const Behind& behind : behind_) {
            const bool found = std::regex_search(windowStart, at, behind.expression, flags);
            if (found == behind.negative) return false;
        }
        return true;
    }

    std::wregex main_;
    std::vector<Behind> behind_;
};

// A regex error in words.
std::wstring RegexErrorText(const std::exception& error) {
    if (const auto* own = dynamic_cast<const UserRegexError*>(&error)) return own->message();
    if (const auto* regex = dynamic_cast<const std::regex_error*>(&error)) {
        switch (regex->code()) {
        case std::regex_constants::error_collate: return L"无效的排序元素名";
        case std::regex_constants::error_ctype: return L"无效的字符类名，如 [[:alpha:]] 写错";
        case std::regex_constants::error_escape: return L"无效的转义，或末尾多了一个 \\";
        case std::regex_constants::error_backref: return L"反向引用 \\1 等指向的分组不存在";
        case std::regex_constants::error_brack: return L"方括号 [ ] 不配对";
        case std::regex_constants::error_paren: return L"圆括号 ( ) 不配对";
        case std::regex_constants::error_brace: return L"花括号 { } 不配对";
        case std::regex_constants::error_badbrace: return L"{ } 里的次数无效";
        case std::regex_constants::error_range: return L"字符范围无效，如 [z-a]";
        case std::regex_constants::error_space: return L"内存不足";
        case std::regex_constants::error_badrepeat: return L"*、+、?、{ 前面没有可以重复的内容";
        case std::regex_constants::error_complexity: return L"表达式过于复杂，或文本太长";
        case std::regex_constants::error_stack: return L"表达式过于复杂，或文本太长（栈空间不足）";
        default: return L"语法错误";
        }
    }
    return Utf8ToWide(error.what());
}
