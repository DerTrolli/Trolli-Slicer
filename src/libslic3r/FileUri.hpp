#ifndef slic3r_FileUri_hpp_
#define slic3r_FileUri_hpp_

#include <cctype>
#include <string>

namespace Slic3r {

// Desktops hand a double-clicked file over as "file:///home/me/My%20Cube.3mf" (the %U of a .desktop file).
// Returns the plain path of such an address; anything else comes back unchanged.
inline std::string path_from_file_uri(const std::string& text)
{
    static const std::string scheme = "file://";
    if (text.size() <= scheme.size())
        return text;
    for (size_t i = 0; i < scheme.size(); ++i)
        if (std::tolower((unsigned char) text[i]) != scheme[i])
            return text;
    size_t pos = scheme.size();
    if (text.compare(pos, 10, "localhost/") == 0)
        pos += 9;
    if (text[pos] != '/') // a file on another computer
        return text;

    const auto hex = [](char c) -> int {
        return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    };
    std::string path;
    path.reserve(text.size() - pos);
    for (; pos < text.size(); ++pos) {
        if (text[pos] == '%' && pos + 2 < text.size()) {
            const int high = hex(text[pos + 1]), low = hex(text[pos + 2]);
            if (high >= 0 && low >= 0) {
                if (high == 0 && low == 0) // no path contains a zero byte
                    return text;
                path += char(high * 16 + low);
                pos += 2;
                continue;
            }
        }
        path += text[pos];
    }
#ifdef _WIN32
    // file:///C:/dir/a.3mf: the slash before the drive letter is not part of the path
    if (path.size() >= 3 && path[0] == '/' && std::isalpha((unsigned char) path[1]) && path[2] == ':')
        path.erase(0, 1);
#endif
    return path;
}

} // namespace Slic3r

#endif // slic3r_FileUri_hpp_
