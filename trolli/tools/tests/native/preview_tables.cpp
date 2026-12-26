// Trolli Slicer: writes everything the new preview renderer would hand to the graphics card, and every slider position, as text.
// Two versions of PathData.cpp must give the same text for the same G-code:
//   cmake --build . --target trolli_preview_tables            (PathData.* of this source)
//   cmake -DTROLLI_PATHDATA_DIR=<folder with other PathData.*> .. and build again
//   trolli_preview_tables file.gcode > tables.txt
#include "PathData.hpp"
#include "libslic3r/PrintConfig.hpp"
#include <cinttypes>
#include <cstdio>
#include <malloc.h>

using namespace Slic3r;
using namespace Slic3r::GUI;

namespace {
uint64_t hash_of(const void* data, size_t size)
{
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < size; ++i)
        h = (h ^ static_cast<const unsigned char*>(data)[i]) * 1099511628211ull;
    return h;
}
} // namespace

// in place of BufferTexture.cpp: no graphics card needed
BufferTexture::~BufferTexture() {}
void BufferTexture::Upload(const float* data, size_t count, EFormat format)
{
    printf("  up %d %zu %016" PRIx64 "\n", int(format), count, hash_of(data, count * sizeof(float)));
    _texelCount = count;
}
void BufferTexture::Upload(const std::vector<float>& data, EFormat format) { Upload(data.data(), data.size(), format); }
void BufferTexture::Bind(unsigned int) const {}
void BufferTexture::Reset() {}

int main(int argc, char** argv)
{
    GCodeProcessor::s_IsBBLPrinter = false; // otherwise the layer marks are not found
    for (int a = 1; a < argc; ++a) {
        GCodeProcessor processor;
        processor.process_file(argv[a]);
        const GCodeProcessorResult& result = processor.get_result();
        printf("%s: %zu moves\n", argv[a], result.moves.size());

        const size_t before = mallinfo2().uordblks;
        PathLayerStack stack;
        stack.BuildFromResult(result);
        fprintf(stderr, "%s: %zu layers, tables %.1f MB", argv[a], stack.LayerCount(), (mallinfo2().uordblks - before) / 1048576.);

        auto dump = [&](const char* name) {
            printf("== %s\n", name);
            stack.RefreshVisibleSteps();
            stack.RefreshMoveAttributes(result);
            for (size_t i = 0; i < stack.LayerCount(); ++i) {
                PathLayerData& layer = stack.Layer(i);
                const auto ends = stack.ComputeSliderEndpoints(uint32_t(i));
                const uint32_t mid = (layer.FirstSid() + layer.LastSid()) / 2;
                printf("%zu z %.4f sid %u %u n %zu %zu cut %u %u ends %u %u\n", i, layer.Z(), layer.FirstSid(), layer.LastSid(), layer.PathStepRecordCount(),
                    layer.MarkerStepRecordCount(), layer.PathStepCountUpTo(mid), layer.MarkerStepCountUpTo(mid), ends.first, ends.second);
                layer.UploadTables(result);
            }
            printf("any %d\n", int(stack.AnyVisibleSteps()));
        };
        dump("start");
        fprintf(stderr, ", after the first upload %.1f MB\n", (mallinfo2().uordblks - before) / 1048576.);
        for (unsigned int view = 0; view <= PathViewType::LAYER_TIME_LOG; ++view) {
            stack.SetViewType(view);
            dump("view");
        }
        stack.SetViewType(PathViewType::COLOR_PRINT);
        stack.SetFilamentVisible({ true, false, true, false });
        dump("two filaments");
        stack.SetFilamentVisible({});
        for (EMoveType type : { EMoveType::Travel, EMoveType::Wipe, EMoveType::Retract, EMoveType::Unretract, EMoveType::Tool_change }) {
            stack.SetMoveTypeVisible(type, true);
            dump("move type on");
        }
        stack.SetMoveTypeVisible(EMoveType::Extrude, false);
        dump("no lines");
        stack.SetMoveTypeVisible(EMoveType::Extrude, true);
        stack.SetRoleVisibilityFlags(stack.RoleVisibilityFlags() & ~(1u << erExternalPerimeter));
        dump("no outer walls");
    }
    return 0;
}
