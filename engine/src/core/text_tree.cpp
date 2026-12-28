// engine/src/core/text_tree.cpp — see text_tree.hpp. Lesson 9.8.
#include <engine/core/text_tree.hpp>

#include <engine/core/arena.hpp>
#include <engine/core/assert.hpp>

#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace engine {
namespace {

[[nodiscard]] bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r'; }

/// Where a word without quotes ends.
[[nodiscard]] bool ends_word(char c) { return is_space(c) || c == '\n' || c == ';' || c == '{' || c == '}' || c == '"'; }

/// `strtod` and `printf` use the decimal point of the country the program is set to, and in half
/// the world that is a comma. Nobody in this engine sets one; a library might.
[[nodiscard]] char decimal_point()
{
    const lconv* const here = std::localeconv();
    return here != nullptr && here->decimal_point != nullptr && here->decimal_point[0] != '\0' ? here->decimal_point[0] : '.';
}

class parser
{
public:
    parser(std::string_view text, arena& memory)
        : memory_(memory),
          words_(memory),
          ends_(memory)
    {
        const std::span<char> copy = memory.make_array<char>(text.size());
        std::copy(text.begin(), text.end(), copy.begin());
        text_ = {copy.data(), copy.size()};
        if (text_.starts_with("\xEF\xBB\xBF")) { at_ = 3; }   // some editors put a mark there
    }

    text_tree run()
    {
        // Where to hang the next node: first on the tree itself, then on the node before it.
        // `ends_` has the same for every brace that is open, so nothing here has to recurse.
        const text_node** link = &tree_.first;
        while (tree_.ok())
        {
            skip_space();
            if (at_ == text_.size()) { break; }
            const char c = text_[at_];
            if (c == '\n') { next_line(); }
            else if (c == ';') { ++at_; }
            else if (c == '}')
            {
                if (ends_.empty()) { return fail(line_, "a '}' and nothing was open"); }
                link = ends_.back().link;
                ends_.pop_back();
                ++at_;
            }
            else if (c == '{') { return fail(line_, "a '{' needs a name before it, on the same line"); }
            else
            {
                text_node* const n = read_node();
                if (n == nullptr) { break; }
                *link = n;
                link = &n->next;
                skip_space();
                if (at_ < text_.size() && text_[at_] == '{')
                {
                    if (ends_.size() == static_cast<std::size_t>(k_text_depth)) { return fail(line_, "too many braces inside each other"); }
                    ends_.push_back({link, line_});
                    link = &n->first;
                    ++at_;
                }
            }
        }
        if (tree_.ok() && !ends_.empty()) { return fail(ends_.back().line, "this '{' is never closed"); }
        return tree_;
    }

private:
    struct open_brace
    {
        const text_node** link;
        int line;
    };

    text_tree fail(int line, std::string what)
    {
        tree_ = {nullptr, line, std::move(what)};
        return tree_;
    }

    void next_line()
    {
        ++at_;
        ++line_;
    }

    void skip_space()
    {
        while (at_ < text_.size() && is_space(text_[at_])) { ++at_; }
        if (text_.substr(at_).starts_with("//"))
        {
            while (at_ < text_.size() && text_[at_] != '\n') { ++at_; }
        }
    }

    /// The name and the values, up to a brace, a ';' or the end of the line.
    text_node* read_node()
    {
        words_.clear();
        const int line = line_;
        while (at_ < text_.size() && std::string_view("\n;{}").find(text_[at_]) == std::string_view::npos)
        {
            std::string_view w;
            if (!(text_[at_] == '"' ? read_quoted(w) : read_word(w))) { return nullptr; }
            words_.push_back(w);
            skip_space();
        }
        const std::span<std::string_view> values = memory_.make_array<std::string_view>(words_.size() - 1);
        std::copy(words_.begin() + 1, words_.end(), values.begin());
        text_node* const n = memory_.make<text_node>();
        n->name = words_.front();
        n->values = values;
        n->line = line;
        return n;
    }

    bool read_word(std::string_view& out)
    {
        const std::size_t from = at_;
        while (at_ < text_.size() && !ends_word(text_[at_]))
        {
            if (static_cast<unsigned char>(text_[at_]) < 0x20)
            {
                (void)fail(line_, "a character that is not text; is this the right file?");
                return false;
            }
            ++at_;
        }
        out = text_.substr(from, at_ - from);
        return true;
    }

    bool read_quoted(std::string_view& out)
    {
        const std::size_t from = ++at_;
        // A backslash and a character become one, so what comes out is never longer than what
        // went in, and it can be put together where it stands: the text is our own copy.
        char* const room = const_cast<char*>(text_.data());
        std::size_t to = from;
        for (; at_ < text_.size() && text_[at_] != '"' && text_[at_] != '\n'; ++at_)
        {
            char c = text_[at_];
            if (c == '\\' && at_ + 1 < text_.size())
            {
                const char e = text_[++at_];
                if (e != 'n' && e != 't' && e != '"' && e != '\\')
                {
                    (void)fail(line_, "after a \\ there may be another, or a \", an n or a t");
                    return false;
                }
                c = e == 'n' ? '\n' : e == 't' ? '\t'
                                               : e;
            }
            room[to++] = c;
        }
        if (at_ == text_.size() || text_[at_] == '\n')
        {
            (void)fail(line_, "a '\"' that is not closed on its line");
            return false;
        }
        ++at_;
        out = text_.substr(from, to - from);
        return true;
    }

    arena& memory_;
    std::string_view text_;
    std::size_t at_ = 0;
    int line_ = 1;
    arena_vector<std::string_view> words_;
    arena_vector<open_brace> ends_;
    text_tree tree_;
};

} // namespace

const text_node* text_node::find(std::string_view child) const
{
    const text_node* n = first;
    while (n != nullptr && n->name != child) { n = n->next; }
    return n;
}

text_tree parse_text(std::string_view text, arena& memory) { return parser(text, memory).run(); }

bool read_number(std::string_view word, double& out)
{
    char buffer[64];
    if (word.empty() || word.size() >= sizeof buffer || word.find_first_not_of("0123456789+-.eE") != std::string_view::npos) { return false; }
    std::memcpy(buffer, word.data(), word.size());
    buffer[word.size()] = '\0';
    if (char* const point = std::strchr(buffer, '.')) { *point = decimal_point(); }
    char* end = nullptr;
    out = std::strtod(buffer, &end);
    return end == buffer + word.size() && std::isfinite(out);
}

text_writer& text_writer::node(std::string_view name)
{
    if (opened_)
    {
        text_ += " {";
        ++depth_;
        opened_ = false;
    }
    if (!text_.empty()) { text_ += '\n'; }
    if (gap_) { text_ += '\n'; }
    gap_ = false;
    text_.append(static_cast<std::size_t>(4 * depth_), ' ');
    const std::size_t before = text_.size();
    word(name);
    text_.erase(before, 1);   // the space that `word` puts before a value
    return *this;
}

text_writer& text_writer::word(std::string_view w)
{
    text_ += ' ';
    const bool plain = !w.empty() && !w.starts_with("//")
                    && std::none_of(w.begin(), w.end(), [](char c) { return ends_word(c) || c == '\\' || static_cast<unsigned char>(c) < 0x20; });
    if (plain)
    {
        text_ += w;
        return *this;
    }
    text_ += '"';
    for (const char c : w)
    {
        if (c == '"' || c == '\\') { text_ += '\\'; }
        if (c == '\n') { text_ += "\\n"; }
        else if (c == '\t') { text_ += "\\t"; }
        else { text_ += c; }
    }
    text_ += '"';
    return *this;
}

text_writer& text_writer::number(float v, double unit)
{
    ENGINE_ASSERT(std::isfinite(v));
    // Six digits are enough for most numbers that people write, nine for every `float`. With a
    // unit it can take more. So: try, read it back, and stop when it is the same. (`to_chars`
    // does this in one step. Not all of our compilers have it for `float`.)
    const double shown = v == 0.0f ? 0.0 : static_cast<double>(v) / unit;   // no "-0"
    char buffer[40];
    for (int digits = 6; digits <= 17; ++digits)
    {
        const int n = std::snprintf(buffer, sizeof buffer, "%.*g", digits, shown);
        if (char* const point = std::strchr(buffer, decimal_point())) { *point = '.'; }
        double back = 0.0;
        if (read_number({buffer, static_cast<std::size_t>(n)}, back) && static_cast<float>(back * unit) == v) { break; }
    }
    text_ += ' ';
    text_ += buffer;
    return *this;
}

void text_writer::open()
{
    ENGINE_ASSERT(!text_.empty() && !opened_);
    opened_ = true;
}

void text_writer::close()
{
    if (opened_)
    {
        opened_ = false;
        return;
    }
    ENGINE_ASSERT(depth_ > 0);
    --depth_;
    text_ += '\n';
    text_.append(static_cast<std::size_t>(4 * depth_), ' ');
    text_ += '}';
}

std::string text_writer::take()
{
    ENGINE_ASSERT(depth_ == 0 && !opened_);
    if (!text_.empty()) { text_ += '\n'; }
    gap_ = false;
    std::string out;
    out.swap(text_);
    return out;
}

void write_node(text_writer& to, const text_node& n)
{
    to.node(n.name);
    for (const std::string_view v : n.values) { to.word(v); }
    to.open();
    for (const text_node* c = n.first; c != nullptr; c = c->next) { write_node(to, *c); }
    to.close();
}

} // namespace engine
