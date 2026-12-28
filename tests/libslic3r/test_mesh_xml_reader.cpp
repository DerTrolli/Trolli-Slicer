// Trolli Slicer: the quick reader for points and triangles has to give the same as expat alone.
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "libslic3r/Format/MeshXmlReader.hpp"

using namespace Slic3r;

namespace {
struct Mesh
{
    std::vector<std::array<float, 3>> vertices;
    std::vector<std::array<int, 3>>   triangles;
    std::vector<std::string>          texts;
    bool                              ok { false };
    size_t                            line { 0 };
    size_t                            direct { 0 }; // elements that expat did not see

    void add_vertex(float x, float y, float z) { vertices.push_back({ x, y, z }); ++ direct; }
    void add_triangle(int a, int b, int c, const char **attributes, unsigned int num)
    {
        triangles.push_back({ a, b, c });
        texts.emplace_back();
        for (unsigned int i = 6; i < num; i += 2)
            texts.back() += std::string(attributes[i]) + "=" + attributes[i + 1] + ";";
        ++ direct;
    }
    bool same(const Mesh &o) const
    {
        return ok == o.ok && (! ok || (vertices.size() == o.vertices.size() && triangles == o.triangles && texts == o.texts &&
            (vertices.empty() || std::memcmp(vertices.data(), o.vertices.data(), vertices.size() * sizeof(vertices.front())) == 0))) && line == o.line;
    }
};
using Reader = MeshXmlReader<Mesh>;
struct State { Mesh mesh; Reader *reader { nullptr }; XML_Parser parser; };

float to_float(const char *t) { float v = 0.f; fast_float::from_chars(t, t + strlen(t), v); return v; }

void XMLCALL on_start(void *data, const char *name, const char **a)
{
    State &s = *static_cast<State*>(data);
    auto get = [a](const char *key) { for (int i = 0; a[i]; i += 2) if (strcmp(a[i], key) == 0) return a[i + 1]; return ""; };
    if (strcmp(name, "vertices") == 0) {
        s.mesh.vertices.clear();
        if (s.reader) s.reader->list_starts(Reader::List::Vertices);
    } else if (strcmp(name, "triangles") == 0) {
        s.mesh.triangles.clear();
        s.mesh.texts.clear();
        if (s.reader) s.reader->list_starts(Reader::List::Triangles);
    } else if (strcmp(name, "vertex") == 0)
        s.mesh.vertices.push_back({ to_float(get("x")), to_float(get("y")), to_float(get("z")) });
    else if (strcmp(name, "triangle") == 0) {
        s.mesh.triangles.push_back({ atoi(get("v1")), atoi(get("v2")), atoi(get("v3")) });
        s.mesh.texts.emplace_back();
        for (int i = 0; a[i]; i += 2)
            if (strcmp(a[i], "v1") && strcmp(a[i], "v2") && strcmp(a[i], "v3"))
                s.mesh.texts.back() += std::string(a[i]) + "=" + a[i + 1] + ";";
    }
}

Mesh read(const std::string &xml, bool quick, std::mt19937 *rnd, size_t max_part)
{
    State s;
    s.parser = XML_ParserCreate(nullptr);
    Reader reader(s.parser, s.mesh);
    if (quick) s.reader = &reader;
    XML_SetUserData(s.parser, &s);
    XML_SetStartElementHandler(s.parser, on_start);
    s.mesh.ok = true;
    for (size_t at = 0; at < xml.size() && s.mesh.ok;) {
        const size_t n = std::min(xml.size() - at, rnd ? 1 + (*rnd)() % max_part : max_part);
        const bool last = at + n == xml.size();
        s.mesh.ok = quick ? reader.parse(xml.data() + at, n, last) : XML_Parse(s.parser, xml.data() + at, int(n), last) != XML_STATUS_ERROR;
        at += n;
    }
    s.mesh.line = quick ? reader.line_number() : XML_GetCurrentLineNumber(s.parser);
    XML_ParserFree(s.parser);
    return s.mesh;
}

std::string number(std::mt19937 &rnd)
{
    char buf[64];
    const double v = (double(rnd()) / 4e9 - 0.5) * std::pow(10., int(rnd() % 8) - 3);
    switch (rnd() % 12) {
    case 0:  snprintf(buf, sizeof(buf), "%.9e", v); break;
    case 1:  snprintf(buf, sizeof(buf), "%d", int(v)); break;
    default: snprintf(buf, sizeof(buf), "%.9g", v);
    }
    return buf;
}

std::string model(std::mt19937 &rnd, int odd)
{
    auto        pick = [&rnd, odd]() { return odd > 0 && rnd() % odd == 0; };
    const char *space[] = { "\n", "\n     ", "\r\n\t", "", " " };
    const char *gap = space[rnd() % 5];
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<model unit=\"millimeter\">\n<resources>";
    for (int object = 1 + rnd() % 3; object > 0; -- object) {
        s += "<object id=\"1\"><mesh>\n<vertices>";
        for (int i = rnd() % 60; i > 0; -- i) {
            s += gap;
            if (! pick()) s += "<vertex x=\"" + number(rnd) + "\" y=\"" + number(rnd) + "\" z=\"" + number(rnd) + (rnd() % 9 ? "\"/>" : "\" />");
            else switch (rnd() % 12) {
            case 0:  s += "<vertex y=\"1\" x=\"" + number(rnd) + "\" z=\"3\"/>"; break;
            case 1:  s += "<!-- <vertex x=\"1\" y=\"2\" z=\"3\"/> <vertices> -->"; break;
            case 2:  s += "<vertex x='1' y='2' z='3'/>"; break;
            case 3:  s += "<vertex x=\"1\" y=\"2\" z=\"3\"></vertex>"; break;
            case 4:  s += "<vertex x=\"&#49;\" y=\"2\" z=\"3\"/>"; break;
            case 5:  s += "<vertex x=\"\" y=\" 2\" z=\"+3\"/>"; break;
            case 6:  s += "<vertex  x=\"1\"\ny=\"2\" z=\"3\"/>"; break;
            case 7:  s += "<vertex x=\"1e99\" y=\"nan\" z=\"-inf\"/>"; break;
            case 8:  s += "<vertex x=\"1abc\" y=\"2\" z=\"3\"/>"; break;
            case 9:  s += "<vertex x=\"1\" y=\"2\" z=\"3\" w=\"4\"/>"; break;
            case 10: s += "<![CDATA[<vertices><vertex x=\"1\" y=\"2\" z=\"3\"/>]]>"; break;
            default: s += "some text > here";
            }
        }
        s += rnd() % 8 ? "\n</vertices>\n<triangles>" : "</vertices>\n<vertices/>\n<vertex x=\"1\" y=\"2\" z=\"3\"/><triangles note=\"a>b\">";
        for (int i = rnd() % 60; i > 0; -- i) {
            s += gap;
            auto n = [&rnd]() { return std::to_string(rnd() % 1000000); };
            if (! pick()) {
                s += "<triangle v1=\"" + n() + "\" v2=\"" + n() + "\" v3=\"" + n() + "\"";
                if (rnd() % 4 == 0) s += " paint_color=\"" + std::string(rnd() % 90, '8') + "4C\"";
                if (rnd() % 9 == 0) s += " paint_supports=\"" + n() + "\" p:x-1=\"a = 'b'\"";
                s += rnd() % 9 ? "/>" : " />";
            } else switch (rnd() % 11) {
            case 0:  s += "<triangle v2=\"1\" v1=\"2\" v3=\"3\"/>"; break;
            case 1:  s += "<!-- <triangles><triangle v1=\"1\" v2=\"2\" v3=\"3\"/> -->"; break;
            case 2:  s += "<triangle v1=\"-1\" v2=\"2\" v3=\"3\"/>"; break;
            case 3:  s += "<triangle v1=\"1\" v2=\"2\" v3=\"3\" t=\"&lt;&amp;\"/>"; break;
            case 4:  s += "<triangle v1=\"1\" v2=\"2\" v3=\"3\" t=\"\xC3\xA4\"/>"; break;
            case 5:  s += "<triangle v1=\"1\" v2=\"2\" v3=\"3\" t=\"a\tb\nc>d\"/>"; break;
            case 6:  s += "<triangle v1=\"1\" v2=\"2\" v3=\"3\" t=\"1\" u=\"2\" v=\"3\" w=\"4\" x=\"5\" y=\"6\" z=\"7\" a=\"8\" b=\"9\" c=\"0\" d=\"1\" e=\"2\" f=\"3\" g=\"4\"/>"; break;
            case 7:  s += "<triangle v1=\"1234567890\" v2=\"2\" v3=\"3\"/>"; break;
            case 8:  s += "<triangle v1=\"1\" v2=\"2\" v3=\"3\">x</triangle>"; break;
            case 9:  s += rnd() % 6 ? "<other/>" : "<triangle v1=\"1\" v2=\"2\" v3=\"3\" t=\"1\" t=\"2\"/>"; break;
            default: s += rnd() % 6 ? "<?note <triangles> ?>" : "<triangle v1=\"1\" v2=\"2\" v3=\"3\" v1=\"2\"/>";
            }
        }
        s += "</triangles></mesh></object>\n";
    }
    return s + "</resources>\n</model>\n";
}
} // namespace

TEST_CASE("Points and triangles are read as expat does it", "[MeshXmlReader]")
{
    std::mt19937 rnd(1);
    size_t different = 0, direct = 0, failed = 0;
    std::string example;
    for (int i = 0; i < 60000; ++ i) {
        std::string xml = model(rnd, i % 4 == 0 ? 0 : i % 4 == 1 ? 40 : 6);
        // damaged files: a character changed, or the end is missing
        if (i % 5 == 0)
            xml[rnd() % xml.size()] = "<>\"/ =&x\n1"[rnd() % 10];
        if (i % 11 == 0)
            xml.resize(1 + rnd() % xml.size());
        const Mesh a = read(xml, false, nullptr, xml.size());
        const Mesh b = read(xml, true, i % 3 ? &rnd : nullptr, i % 3 == 0 ? xml.size() : i % 3 == 1 ? 12 : 400);
        direct += b.direct;
        failed += ! a.ok;
        if (! a.same(b) && different ++ == 0)
            example = "ok " + std::to_string(a.ok) + std::to_string(b.ok) + " vertices " + std::to_string(a.vertices.size()) + " " + std::to_string(b.vertices.size()) +
                " triangles " + std::to_string(a.triangles.size()) + " " + std::to_string(b.triangles.size()) + " line " + std::to_string(a.line) + " " + std::to_string(b.line) + "\n" + xml;
    }
    INFO(example);
    printf("different %zu, read directly %zu elements, damaged %zu files\n%s\n", different, direct, failed, example.substr(0, 3000).c_str());
    REQUIRE(different == 0);
    REQUIRE(direct > 1000000);
    REQUIRE(failed > 1000);
}

TEST_CASE("A plain list never reaches expat, a file with DOCTYPE always does", "[MeshXmlReader]")
{
    const std::string list = "<m><vertices>\n<vertex x=\"1\" y=\"2\" z=\"3\"/>\n</vertices><triangles><triangle v1=\"0\" v2=\"1\" v3=\"2\" paint_color=\"8\"/></triangles></m>";
    for (size_t part = 1; part <= list.size(); ++ part) {
        const Mesh mesh = read(list, true, nullptr, part);
        REQUIRE(mesh.ok);
        REQUIRE(mesh.direct == 2);
        REQUIRE(mesh.texts.front() == "paint_color=8;");
        const Mesh with_type = read("<!DOCTYPE m [<!ATTLIST vertex w CDATA \"1\">]>" + list, true, nullptr, part);
        REQUIRE(with_type.ok);
        REQUIRE(with_type.direct == 0);
        REQUIRE(with_type.vertices.size() == 1);
    }
}
