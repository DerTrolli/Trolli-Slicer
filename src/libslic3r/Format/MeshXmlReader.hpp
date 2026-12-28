#pragma once
// Trolli Slicer: reads the long lists of points and triangles of a 3MF file without the XML parser.
//
// Nearly the whole file consists of <vertex x="1" y="2" z="3"/> and <triangle v1="1" v2="2" v3="3"/>. Expat splits each of them into names
// and values, copies these and calls two functions per element. Here the elements in exactly this form are read directly, straight after
// <vertices> or <triangles>. Everything else goes to expat, and so does the rest of a list from the first element that looks different (other
// order, comments, escaped characters, ...). So every file gives the same mesh as before, it is only a matter of speed.

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string>
#include <system_error>

#include <expat.h>
#include <fast_float/fast_float.h>

namespace Slic3r {

// Sink: void add_vertex(float x, float y, float z);
//       void add_triangle(int v1, int v2, int v3, const char **attributes, unsigned int num_attributes);
//            attributes as expat has them (names and values). The first six are v1, v2 and v3 without their values.
template<class Sink> class MeshXmlReader
{
public:
    enum class List { None, Vertices, Triangles };

    MeshXmlReader(XML_Parser parser, Sink &sink) : m_parser(parser), m_sink(sink) {}

    // To be called by the handler of the parser at the start of <vertices> and <triangles>.
    void list_starts(List list) { if (XML_GetCurrentByteIndex(m_parser) == m_tag_at) m_started = list; }

    // Same as XML_Parse().
    bool parse(const char *data, size_t size, bool last)
    {
        if (m_off)
            return feed(data, size, last);
        // The text starts with what was left of the last call, and ends with zeros, so that comparing with a few characters never leaves it.
        m_text.append(data, size);
        const size_t text_size = m_text.size();
        m_text.append(PADDING, '\0');
        char *pos = m_text.data();
        char *end = pos + text_size;
        while (pos < end) {
            if (m_list != List::None) {
                const bool more = m_list == List::Vertices ? read_vertices(pos, end) : read_triangles(pos, end);
                if (more && ! last && size_t(end - pos) < MAX_REST)
                    break;
                m_list = List::None;
                continue;
            }
            // Look for the start of a list, everything before it is for expat.
            char *tag = pos;
            List  list = List::None;
            bool  cut_off = false;
            for (; (tag = static_cast<char*>(std::memchr(tag, '<', end - tag))) != nullptr; ++ tag) {
                if (! last && end - tag < 16 && size_t(end - pos) < MAX_REST) {
                    cut_off = true;
                    break;
                }
                if (starts_with(tag, "<vertices"))
                    list = List::Vertices;
                else if (starts_with(tag, "<triangles"))
                    list = List::Triangles;
                else {
                    if (starts_with(tag, "<!DOCTYPE"))
                        m_off = true; // could define anything
                    continue;
                }
                break;
            }
            if (m_off || tag == nullptr) {
                if (! feed(pos, end - pos, false))
                    return false;
                pos = end;
                break;
            }
            if (! feed(pos, tag - pos, false))
                return false;
            pos = tag;
            if (cut_off)
                break;
            char *tag_end = static_cast<char*>(std::memchr(tag, '>', end - tag));
            if (tag_end == nullptr) {
                if (! last && size_t(end - pos) < MAX_REST)
                    break;
                tag_end = end - 1;
            }
            ++ tag_end;
            m_tag_at  = m_fed;
            m_started = List::None;
            const bool ok = feed(tag, tag_end - tag, false);
            m_tag_at  = -1;
            if (! ok)
                return false;
            // <vertices/> is over already
            if (m_started == list && tag_end[-1] == '>' && tag_end[-2] != '/')
                m_list = list;
            pos = tag_end;
        }
        m_text.resize(text_size);
        m_text.erase(0, pos - m_text.data());
        return ! last || feed("", 0, true);
    }

    size_t line_number() const { return size_t(XML_GetCurrentLineNumber(m_parser)) + m_lines; }

private:
    static constexpr const size_t       PADDING        = 32;
    static constexpr const size_t       MAX_REST       = 1 << 20;
    static constexpr const unsigned int MAX_ATTRIBUTES = 32; // names and values

    bool feed(const char *data, size_t size, bool last)
    {
        m_fed += XML_Index(size);
        return (size == 0 && ! last) || XML_Parse(m_parser, data, int(size), last) != XML_STATUS_ERROR;
    }

    template<size_t N> static bool starts_with(const char *pos, const char (&text)[N]) { return std::memcmp(pos, text, N - 1) == 0; }

    static bool is_space(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }

    void skip_space(char *&pos, const char *end)
    {
        // A line ends with \n or \r\n. A single \r counts as a line too, it is left to expat.
        for (; pos < end && is_space(*pos) && (*pos != '\r' || pos[1] == '\n'); ++ pos)
            m_lines += *pos == '\n';
    }

    // After the last attribute. Moves pos behind the element.
    static bool element_ends(char *&pos)
    {
        char *p = pos;
        if (*p == ' ')
            ++ p;
        if (p[0] != '/' || p[1] != '>')
            return false;
        pos = p + 2;
        return true;
    }

    // The element at pos was not understood: is it just not there completely?
    static bool cut_off(const char *pos, const char *end) { return std::memchr(pos, '>', end - pos) == nullptr; }

    static bool read_number(const char *&p, const char *end, float &value)
    {
        const auto res = fast_float::from_chars(p, end, value);
        p = res.ptr;
        return res.ec == std::errc();
    }

    static bool read_number(const char *&p, const char *, int &value)
    {
        const char *begin = p;
        value = 0;
        for (; *p >= '0' && *p <= '9' && p - begin < 9; ++ p)
            value = value * 10 + (*p - '0');
        return p != begin;
    }

    // Both return true if they need more text, false if something else follows at pos.
    bool read_vertices(char *&pos, char *end)
    {
        for (;;) {
            skip_space(pos, end);
            const char *p = pos;
            float       x, y, z;
            if (! starts_with(p, "<vertex x=\"") || ! read_number(p += 11, end, x) ||
                ! starts_with(p, "\" y=\"")      || ! read_number(p +=  5, end, y) ||
                ! starts_with(p, "\" z=\"")      || ! read_number(p +=  5, end, z) || *p != '"')
                return cut_off(pos, end);
            char *after = pos + (p + 1 - pos);
            if (! element_ends(after))
                return cut_off(pos, end);
            m_sink.add_vertex(x, y, z);
            pos = after;
        }
    }

    bool read_triangles(char *&pos, char *end)
    {
        const char *attributes[MAX_ATTRIBUTES] = { "v1", "", "v2", "", "v3", "" };
        for (;;) {
            skip_space(pos, end);
            const char *p = pos;
            int         v1, v2, v3;
            if (! starts_with(p, "<triangle v1=\"") || ! read_number(p += 14, end, v1) ||
                ! starts_with(p, "\" v2=\"")        || ! read_number(p +=  6, end, v2) ||
                ! starts_with(p, "\" v3=\"")        || ! read_number(p +=  6, end, v3) || *p != '"')
                return cut_off(pos, end);
            char        *after          = pos + (p + 1 - pos);
            unsigned int num_attributes = 6;
            if (! element_ends(after)) {
                // Painted triangles have further attributes.
                char *text = after;
                do {
                    if (num_attributes == MAX_ATTRIBUTES || *text != ' ')
                        return cut_off(pos, end);
                    char *name = ++ text;
                    while ((*text >= 'a' && *text <= 'z') || (*text >= 'A' && *text <= 'Z') || *text == '_' ||
                           (text != name && ((*text >= '0' && *text <= '9') || *text == ':' || *text == '-')))
                        ++ text;
                    if (text == name || text[0] != '=' || text[1] != '"')
                        return cut_off(pos, end);
                    char *value = text += 2;
                    while (*text >= ' ' && *text <= '~' && *text != '"' && *text != '&' && *text != '<' && *text != '>')
                        ++ text;
                    if (*text != '"')
                        return cut_off(pos, end);
                    attributes[num_attributes ++] = name;
                    attributes[num_attributes ++] = value;
                    ++ text;
                } while (! element_ends(text));
                // Every string ends where its = or " was, but only once it is sure that expat does not have to read it.
                for (unsigned int i = 6; i < num_attributes; i += 2)
                    for (unsigned int j = 0; j < i; j += 2) {
                        const size_t len_i = attributes[i + 1] - attributes[i] - 2;
                        const size_t len_j = j < 6 ? 2 : attributes[j + 1] - attributes[j] - 2;
                        if (len_i == len_j && std::memcmp(attributes[i], attributes[j], len_i) == 0)
                            return false; // the same name twice is an error
                    }
                for (unsigned int i = 6; i < num_attributes; i += 2) {
                    const_cast<char*>(attributes[i + 1])[-2] = '\0';
                    *std::strchr(const_cast<char*>(attributes[i + 1]), '"') = '\0';
                }
                after = text;
            }
            m_sink.add_triangle(v1, v2, v3, attributes, num_attributes);
            pos = after;
        }
    }

    XML_Parser  m_parser;
    Sink       &m_sink;
    std::string m_text;
    List        m_list    { List::None };
    List        m_started { List::None };
    XML_Index   m_fed     { 0 };    // bytes that went to expat
    XML_Index   m_tag_at  { -1 };   // place of the tag in there
    size_t      m_lines   { 0 };    // that expat has not seen
    bool        m_off     { false };
};

} // namespace Slic3r
