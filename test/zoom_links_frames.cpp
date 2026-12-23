// A headless test of the zoom, the orthogonal links, the link segments, the frames and their boxes,
// the dashed links, the per-link width and the frames on the mini-map. It runs Dear ImGui without a
// renderer and drives the editor with mouse events.

#include "imnodes.h"
#include <imgui.h>

#include <math.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(condition)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (!(condition))                                                                          \
        {                                                                                          \
            printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);                   \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (0)

static bool  g_use_frame = false;
static bool  g_use_empty_frame = false;
static float g_node_font_size = 0.0f;
static float g_dash_length = 0.0f;
static float g_dash_gap = 0.0f;
static float g_link_thickness = 0.0f; // pushed around Link() when not 0
static bool  g_use_mini_map = false;

static void SubmitGraph()
{
    if (g_use_frame)
    {
        ImNodes::BeginFrame(1, "Group");
    }

    ImNodes::BeginNode(1);
    ImGui::TextUnformatted("Source");
    g_node_font_size = ImGui::GetFontSize();
    ImNodes::BeginOutputAttribute(11);
    ImGui::TextUnformatted("out");
    ImNodes::EndOutputAttribute();
    ImNodes::EndNode();

    ImNodes::BeginNode(2);
    ImGui::TextUnformatted("Sink");
    ImNodes::BeginInputAttribute(21);
    ImGui::TextUnformatted("in");
    ImNodes::EndInputAttribute();
    ImNodes::EndNode();

    if (g_use_frame)
    {
        ImNodes::EndFrame();
    }

    if (g_use_empty_frame)
    {
        ImNodes::BeginFrame(2, "Empty");
        ImNodes::EndFrame();
    }

    // The dash pattern is pushed around Link() only, as it is read there.
    ImNodes::PushStyleVar(ImNodesStyleVar_LinkDashLength, g_dash_length);
    ImNodes::PushStyleVar(ImNodesStyleVar_LinkDashGap, g_dash_gap);
    if (g_link_thickness > 0.0f)
    {
        ImNodes::PushStyleVar(ImNodesStyleVar_LinkThickness, g_link_thickness);
    }
    ImNodes::Link(100, 11, 21);
    ImNodes::PopStyleVar(g_link_thickness > 0.0f ? 3 : 2);
}

static void RunFrame(const ImVec2& mouse, const bool mouse_down, const float wheel = 0.0f)
{
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1200.0f, 800.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(0, mouse_down);
    if (wheel != 0.0f)
    {
        io.AddMouseWheelEvent(0.0f, wheel);
    }

    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("editor", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    ImNodes::BeginNodeEditor();
    SubmitGraph();
    if (g_use_mini_map)
    {
        ImNodes::MiniMap(0.3f, ImNodesMiniMapLocation_BottomRight);
    }
    ImNodes::EndNodeEditor();
    ImGui::End();
    ImGui::Render();
}

static void RunFrames(const ImVec2& mouse, const bool mouse_down, const int count = 3)
{
    for (int i = 0; i < count; ++i)
    {
        RunFrame(mouse, mouse_down);
    }
}

static bool Near(const float a, const float b, const float tolerance)
{
    return fabsf(a - b) <= tolerance;
}

static ImVec2 OutputPin()
{
    ImVec2    points[64];
    const int count = ImNodes::GetLinkSegments(100, points, 64);
    return count > 0 ? points[0] : ImVec2(-1.0f, -1.0f);
}

// True when the segment from a to b goes through the inside of the node's rectangle.
static bool SegmentCrossesNode(const ImVec2& a, const ImVec2& b, const int node_id)
{
    const float  zoom = ImNodes::EditorContextGetZoom();
    const ImVec2 min = ImNodes::GetNodeScreenSpacePos(node_id);
    const ImVec2 size = ImNodes::GetNodeDimensions(node_id);
    const ImVec2 max = ImVec2(min.x + size.x * zoom, min.y + size.y * zoom);
    for (int s = 0; s <= 100; ++s)
    {
        const float t = s / 100.0f;
        const float x = a.x + (b.x - a.x) * t;
        const float y = a.y + (b.y - a.y) * t;
        if (x > min.x + 1.0f && x < max.x - 1.0f && y > min.y + 1.0f && y < max.y - 1.0f)
        {
            return true;
        }
    }
    return false;
}

static void TestDefaultsAreNeutral()
{
    CHECK(ImNodes::EditorContextGetZoom() == 1.0f);
    RunFrame(ImVec2(600.0f, 600.0f), false, 1.0f);
    CHECK(ImNodes::EditorContextGetZoom() == 1.0f);

    ImVec2    points[64];
    const int count = ImNodes::GetLinkSegments(100, points, 64);
    CHECK(count > 2); // a curve
    CHECK(ImNodes::GetLinkSegments(12345, points, 64) == 0);
}

static void TestZoomAroundTheMouse()
{
    ImNodes::GetIO().ZoomWithMouseWheel = true;
    // Zoom around a point near the source node, so that it stays on the screen.
    const ImVec2 node = ImNodes::GetNodeScreenSpacePos(1);
    const ImVec2 mouse = ImVec2(node.x + 40.0f, node.y + 30.0f);
    RunFrames(mouse, false);
    const ImVec2 node_before = ImNodes::GetNodeScreenSpacePos(1);
    const ImVec2 size_before = ImNodes::GetNodeDimensions(1);
    const float  font_before = g_node_font_size;

    RunFrame(mouse, false, 1.0f);
    RunFrames(mouse, false);
    const float zoom = ImNodes::EditorContextGetZoom();
    CHECK(Near(zoom, 1.1f, 1e-4f));
    const ImVec2 node_after = ImNodes::GetNodeScreenSpacePos(1);
    CHECK(Near(mouse.x - node_after.x, (mouse.x - node_before.x) * zoom, 0.01f));
    CHECK(Near(mouse.y - node_after.y, (mouse.y - node_before.y) * zoom, 0.01f));

    RunFrame(mouse, false, -1.0f);
    RunFrames(mouse, false);
    CHECK(ImNodes::EditorContextGetZoom() == 1.0f);

    for (int i = 0; i < 20; ++i)
    {
        RunFrame(mouse, false, 1.0f);
    }
    RunFrames(mouse, false);
    CHECK(ImNodes::EditorContextGetZoom() == 2.0f);
    // The text is laid out at the zoomed font size, so the node keeps its size in grid space.
    CHECK(Near(g_node_font_size, 2.0f * font_before, 1.0f));
    const ImVec2 size_zoomed = ImNodes::GetNodeDimensions(1);
    CHECK(Near(size_zoomed.x, size_before.x, 0.15f * size_before.x));
    CHECK(Near(size_zoomed.y, size_before.y, 0.15f * size_before.y));

    // The output pin is hovered where it is drawn.
    const ImVec2 pin = OutputPin();
    RunFrames(pin, false);
    int hovered_pin = -1;
    CHECK(ImNodes::IsPinHovered(&hovered_pin) && hovered_pin == 11);

    // Going back down stops on 100% on the way.
    for (int i = 0; i < 8; ++i)
    {
        RunFrame(mouse, false, -1.0f);
    }
    RunFrames(mouse, false);
    CHECK(ImNodes::EditorContextGetZoom() == 1.0f);

    for (int i = 0; i < 40; ++i)
    {
        RunFrame(mouse, false, -1.0f);
    }
    RunFrames(mouse, false);
    CHECK(ImNodes::EditorContextGetZoom() == 0.25f);

    ImNodes::EditorContextSetZoom(1.0f, mouse);
    ImNodes::GetIO().ZoomWithMouseWheel = false;
    RunFrames(mouse, false);
}

static void TestOrthogonalLinkAroundItsNodes()
{
    ImNodes::GetStyle().Flags |= ImNodesStyleFlags_OrthogonalLinks;
    // The input is on the left of the output, and the nodes overlap vertically.
    ImNodes::SetNodeGridSpacePos(1, ImVec2(400.0f, 100.0f));
    ImNodes::SetNodeGridSpacePos(2, ImVec2(100.0f, 120.0f));
    const float zooms[] = {1.0f, 0.5f, 2.0f};
    for (int z = 0; z < 3; ++z)
    {
        ImNodes::EditorContextSetZoom(zooms[z], ImVec2(600.0f, 400.0f));
        RunFrames(ImVec2(1100.0f, 750.0f), false);
        ImVec2    points[64];
        const int count = ImNodes::GetLinkSegments(100, points, 64);
        CHECK(count == 6);
        for (int i = 1; i < count; ++i)
        {
            CHECK(points[i].x == points[i - 1].x || points[i].y == points[i - 1].y);
            CHECK(!SegmentCrossesNode(points[i - 1], points[i], 1));
            CHECK(!SegmentCrossesNode(points[i - 1], points[i], 2));
        }
    }

    // A link to an input on the right takes three segments.
    ImNodes::EditorContextSetZoom(1.0f, ImVec2(600.0f, 400.0f));
    ImNodes::SetNodeGridSpacePos(2, ImVec2(700.0f, 300.0f));
    RunFrames(ImVec2(1100.0f, 750.0f), false);
    ImVec2 points[64];
    CHECK(ImNodes::GetLinkSegments(100, points, 64) == 4);
    ImNodes::GetStyle().Flags &= ~ImNodesStyleFlags_OrthogonalLinks;
}

// A bend shallower than two corner radii: its two arcs meet halfway. The straight part before it is
// hovered as the one after it.
static void TestShallowBendIsHovered()
{
    ImNodes::GetStyle().Flags |= ImNodesStyleFlags_OrthogonalLinks;
    ImNodes::SetNodeGridSpacePos(1, ImVec2(400.0f, 100.0f));
    ImNodes::SetNodeGridSpacePos(2, ImVec2(700.0f, 112.0f));
    const float zooms[] = {1.0f, 0.5f, 2.0f};
    for (int z = 0; z < 3; ++z)
    {
        ImNodes::EditorContextSetZoom(zooms[z], ImVec2(600.0f, 400.0f));
        RunFrames(ImVec2(1100.0f, 750.0f), false);
        ImVec2    points[64];
        const int count = ImNodes::GetLinkSegments(100, points, 64);
        CHECK(count == 4);
        for (int i = 1; i < count; ++i)
        {
            const ImVec2 middle = ImVec2(
                0.5f * (points[i - 1].x + points[i].x), 0.5f * (points[i - 1].y + points[i].y));
            RunFrames(middle, false);
            int hovered_link = 0;
            CHECK(ImNodes::IsLinkHovered(&hovered_link) && hovered_link == 100);
        }
    }
    ImNodes::EditorContextSetZoom(1.0f, ImVec2(600.0f, 400.0f));
    ImNodes::GetStyle().Flags &= ~ImNodesStyleFlags_OrthogonalLinks;
}

static void TestFrameHeaderDragsItsNodes()
{
    g_use_frame = true;
    ImNodes::SetNodeGridSpacePos(1, ImVec2(100.0f, 200.0f));
    ImNodes::SetNodeGridSpacePos(2, ImVec2(400.0f, 250.0f));
    RunFrames(ImVec2(1100.0f, 750.0f), false);

    const ImVec2 node_screen = ImNodes::GetNodeScreenSpacePos(1);
    const float  padding = ImNodes::GetStyle().FramePadding.y;
    const float  header_height = ImGui::GetFontSize() + padding;
    const ImVec2 header =
        ImVec2(node_screen.x + 20.0f, node_screen.y - padding - 0.5f * header_height);
    RunFrames(header, false);
    int hovered_frame = -1;
    CHECK(ImNodes::IsFrameHovered(&hovered_frame) && hovered_frame == 1);

    const ImVec2 start_1 = ImNodes::GetNodeGridSpacePos(1);
    const ImVec2 start_2 = ImNodes::GetNodeGridSpacePos(2);
    RunFrame(header, true);
    for (int i = 1; i <= 10; ++i)
    {
        RunFrame(ImVec2(header.x + 5.0f * i, header.y + 3.0f * i), true);
    }
    RunFrames(ImVec2(header.x + 50.0f, header.y + 30.0f), false);
    const ImVec2 end_1 = ImNodes::GetNodeGridSpacePos(1);
    const ImVec2 end_2 = ImNodes::GetNodeGridSpacePos(2);
    CHECK(Near(end_1.x - start_1.x, 50.0f, 0.01f) && Near(end_1.y - start_1.y, 30.0f, 0.01f));
    CHECK(Near(end_2.x - start_2.x, 50.0f, 0.01f) && Near(end_2.y - start_2.y, 30.0f, 0.01f));
    g_use_frame = false;
}

static void TestFrameRects()
{
    g_use_frame = true;
    g_use_empty_frame = true;
    ImVec2 frame_min, frame_max, header_max;
    const float zooms[] = {1.0f, 2.0f};
    for (int z = 0; z < 2; ++z)
    {
        ImNodes::EditorContextSetZoom(zooms[z], ImVec2(600.0f, 400.0f));
        RunFrames(ImVec2(1100.0f, 750.0f), false);
        const float zoom = ImNodes::EditorContextGetZoom();
        CHECK(ImNodes::GetFrameRects(1, &frame_min, &frame_max, &header_max));

        // The box holds both nodes with the padding around them, and the header above them.
        const ImVec2 padding = ImVec2(
            ImNodes::GetStyle().FramePadding.x * zoom, ImNodes::GetStyle().FramePadding.y * zoom);
        const float  header_height = ImGui::GetFontSize() * zoom + padding.y;
        for (int node_id = 1; node_id <= 2; ++node_id)
        {
            const ImVec2 min = ImNodes::GetNodeScreenSpacePos(node_id);
            const ImVec2 dimensions = ImNodes::GetNodeDimensions(node_id);
            const ImVec2 size = ImVec2(dimensions.x * zoom, dimensions.y * zoom);
            CHECK(frame_min.x <= min.x - padding.x + 0.5f);
            CHECK(frame_min.y <= min.y - padding.y - header_height + 0.5f);
            CHECK(frame_max.x >= min.x + size.x + padding.x - 0.5f);
            CHECK(frame_max.y >= min.y + size.y + padding.y - 0.5f);
        }
        CHECK(Near(header_max.x, frame_max.x, 0.01f));
        CHECK(Near(header_max.y - frame_min.y, header_height, 0.01f));

        // The header is where IsFrameHovered() finds the frame.
        const ImVec2 header_middle =
            ImVec2(0.5f * (frame_min.x + header_max.x), 0.5f * (frame_min.y + header_max.y));
        RunFrames(header_middle, false);
        int hovered_frame = -1;
        CHECK(ImNodes::IsFrameHovered(&hovered_frame) && hovered_frame == 1);
    }
    ImNodes::EditorContextSetZoom(1.0f, ImVec2(600.0f, 400.0f));
    RunFrames(ImVec2(1100.0f, 750.0f), false);

    // An unknown frame, a frame with no node and a frame no longer submitted give nothing.
    frame_min = ImVec2(-7.0f, -7.0f);
    CHECK(!ImNodes::GetFrameRects(3, &frame_min, &frame_max, &header_max));
    CHECK(!ImNodes::GetFrameRects(2, &frame_min, &frame_max, &header_max));
    CHECK(frame_min.x == -7.0f && frame_min.y == -7.0f);
    g_use_frame = false;
    g_use_empty_frame = false;
    RunFrames(ImVec2(1100.0f, 750.0f), false);
    CHECK(!ImNodes::GetFrameRects(1, &frame_min, &frame_max, &header_max));
}

static int DrawnVertices()
{
    RunFrames(ImVec2(1100.0f, 750.0f), false);
    return ImGui::GetDrawData()->TotalVtxCount;
}

static void TestDashedLinks()
{
    CHECK(ImNodes::GetStyle().LinkDashLength == 0.0f && ImNodes::GetStyle().LinkDashGap == 0.0f);
    const float zooms[] = {1.0f, 2.0f, 0.25f};
    for (int orthogonal = 0; orthogonal < 2; ++orthogonal)
    {
        if (orthogonal)
        {
            ImNodes::GetStyle().Flags |= ImNodesStyleFlags_OrthogonalLinks;
        }
        for (int z = 0; z < 3; ++z)
        {
            ImNodes::EditorContextSetZoom(zooms[z], ImVec2(600.0f, 400.0f));
            g_dash_length = 0.0f;
            g_dash_gap = 0.0f;
            const int solid = DrawnVertices();
            ImVec2    solid_points[64];
            const int solid_count = ImNodes::GetLinkSegments(100, solid_points, 64);

            // A dash with no gap is solid.
            g_dash_length = 6.0f;
            CHECK(DrawnVertices() == solid);

            // Dashes draw more pieces, on the same route, still hovered between two dashes.
            g_dash_gap = 4.0f;
            CHECK(DrawnVertices() > solid);
            ImVec2    points[64];
            const int count = ImNodes::GetLinkSegments(100, points, 64);
            CHECK(count == solid_count);
            for (int i = 0; i < count && i < solid_count; ++i)
            {
                CHECK(points[i].x == solid_points[i].x && points[i].y == solid_points[i].y);
            }
            const int    middle = count / 2;
            const ImVec2 on_route = ImVec2(
                0.5f * (points[middle - 1].x + points[middle].x),
                0.5f * (points[middle - 1].y + points[middle].y));
            RunFrames(on_route, false);
            int hovered_link = -1;
            CHECK(ImNodes::IsLinkHovered(&hovered_link) && hovered_link == 100);

            // A longer dash draws fewer pieces than a short one.
            const int short_dashes = DrawnVertices();
            g_dash_length = 30.0f;
            CHECK(DrawnVertices() < short_dashes);
        }
        ImNodes::GetStyle().Flags &= ~ImNodesStyleFlags_OrthogonalLinks;
    }
    g_dash_length = 0.0f;
    g_dash_gap = 0.0f;
    ImNodes::EditorContextSetZoom(1.0f, ImVec2(600.0f, 400.0f));
    RunFrames(ImVec2(1100.0f, 750.0f), false);
}

// The bounds of the drawn vertices in the color `color`, its alpha ignored (the anti-aliased fringe
// is transparent). False when none is drawn.
static bool VerticesOfColor(const ImU32 color, ImVec2* min, ImVec2* max)
{
    const ImU32 rgb = color & ~IM_COL32_A_MASK;
    bool        found = false;
    *min = ImVec2(1e9f, 1e9f);
    *max = ImVec2(-1e9f, -1e9f);
    const ImDrawData* data = ImGui::GetDrawData();
    for (int l = 0; l < data->CmdListsCount; ++l)
    {
        const ImDrawList* list = data->CmdLists[l];
        for (int v = 0; v < list->VtxBuffer.Size; ++v)
        {
            const ImDrawVert& vertex = list->VtxBuffer[v];
            if ((vertex.col & ~IM_COL32_A_MASK) != rgb)
            {
                continue;
            }
            found = true;
            min->x = fminf(min->x, vertex.pos.x);
            min->y = fminf(min->y, vertex.pos.y);
            max->x = fmaxf(max->x, vertex.pos.x);
            max->y = fmaxf(max->y, vertex.pos.y);
        }
    }
    return found;
}

// The height of the link's drawn vertices, on an orthogonal route whose middle segment is vertical
// and whose ends are horizontal: the width of the line shows in it.
static float LinkHeight()
{
    RunFrames(ImVec2(1100.0f, 750.0f), false);
    ImVec2 min, max;
    return VerticesOfColor(ImNodes::GetStyle().Colors[ImNodesCol_Link], &min, &max) ? max.y - min.y
                                                                                    : -1.0f;
}

static void TestPerLinkThickness()
{
    ImNodesStyle& style = ImNodes::GetStyle();
    const ImU32   link_color = style.Colors[ImNodesCol_Link];
    style.Colors[ImNodesCol_Link] = IM_COL32(1, 254, 3, 255);
    style.Flags |= ImNodesStyleFlags_OrthogonalLinks;
    const float zooms[] = {1.0f, 2.0f};
    for (int z = 0; z < 2; ++z)
    {
        ImNodes::EditorContextSetZoom(zooms[z], ImVec2(600.0f, 400.0f));
        const float default_height = LinkHeight();
        CHECK(default_height > 0.0f);
        ImVec2    route[64];
        const int count = ImNodes::GetLinkSegments(100, route, 64);

        // Pushed around Link() only, the width widens that link by the extra width at the zoom,
        // on the same route.
        g_link_thickness = style.LinkThickness + 4.0f;
        const float wide_height = LinkHeight();
        CHECK(Near(wide_height - default_height, 4.0f * zooms[z], 1.0f));
        CHECK(style.LinkThickness == 3.0f);
        ImVec2 wide_route[64];
        CHECK(ImNodes::GetLinkSegments(100, wide_route, 64) == count);
        for (int i = 0; i < count; ++i)
        {
            CHECK(wide_route[i].x == route[i].x && wide_route[i].y == route[i].y);
        }

        // The push left the style as it was: without it, the link is back to the default width.
        g_link_thickness = 0.0f;
        CHECK(Near(LinkHeight(), default_height, 0.01f));
    }
    style.Flags &= ~ImNodesStyleFlags_OrthogonalLinks;
    style.Colors[ImNodesCol_Link] = link_color;
    ImNodes::EditorContextSetZoom(1.0f, ImVec2(600.0f, 400.0f));
    RunFrames(ImVec2(1100.0f, 750.0f), false);
}

static void TestFrameBoxesOnTheMiniMap()
{
    ImNodesStyle& style = ImNodes::GetStyle();
    const ImU32   colors[3] = {
        style.Colors[ImNodesCol_MiniMapBackground],
        style.Colors[ImNodesCol_MiniMapNodeBackground],
        style.Colors[ImNodesCol_MiniMapFrameBackground]};
    style.Colors[ImNodesCol_MiniMapBackground] = IM_COL32(11, 12, 13, 255);
    style.Colors[ImNodesCol_MiniMapNodeBackground] = IM_COL32(21, 22, 23, 255);
    style.Colors[ImNodesCol_MiniMapFrameBackground] = IM_COL32(31, 32, 33, 255);
    g_use_mini_map = true;
    const ImVec2 away = ImVec2(600.0f, 40.0f); // over neither a node nor the mini-map
    ImVec2       map_min, map_max, nodes_min, nodes_max, frame_min, frame_max;

    // Without a frame, or with an empty one, the mini-map draws no frame box.
    RunFrames(away, false);
    CHECK(VerticesOfColor(style.Colors[ImNodesCol_MiniMapBackground], &map_min, &map_max));
    CHECK(VerticesOfColor(style.Colors[ImNodesCol_MiniMapNodeBackground], &nodes_min, &nodes_max));
    CHECK(
        !VerticesOfColor(style.Colors[ImNodesCol_MiniMapFrameBackground], &frame_min, &frame_max));
    g_use_empty_frame = true;
    RunFrames(away, false);
    CHECK(
        !VerticesOfColor(style.Colors[ImNodesCol_MiniMapFrameBackground], &frame_min, &frame_max));
    g_use_empty_frame = false;

    // The frame's box holds its nodes with room around them, and the mini-map holds the box, at
    // each zoom.
    g_use_frame = true;
    const float zooms[] = {1.0f, 2.0f, 0.5f};
    for (int z = 0; z < 3; ++z)
    {
        ImNodes::EditorContextSetZoom(zooms[z], ImVec2(600.0f, 400.0f));
        RunFrames(away, false);
        CHECK(VerticesOfColor(style.Colors[ImNodesCol_MiniMapBackground], &map_min, &map_max));
        CHECK(VerticesOfColor(
            style.Colors[ImNodesCol_MiniMapNodeBackground], &nodes_min, &nodes_max));
        CHECK(VerticesOfColor(
            style.Colors[ImNodesCol_MiniMapFrameBackground], &frame_min, &frame_max));
        CHECK(frame_min.x < nodes_min.x - 1.0f && frame_min.y < nodes_min.y - 1.0f);
        CHECK(frame_max.x > nodes_max.x + 1.0f && frame_max.y > nodes_max.y + 1.0f);
        CHECK(frame_min.x >= map_min.x && frame_min.y >= map_min.y);
        CHECK(frame_max.x <= map_max.x && frame_max.y <= map_max.y);
    }
    g_use_frame = false;
    g_use_mini_map = false;
    style.Colors[ImNodesCol_MiniMapBackground] = colors[0];
    style.Colors[ImNodesCol_MiniMapNodeBackground] = colors[1];
    style.Colors[ImNodesCol_MiniMapFrameBackground] = colors[2];
    ImNodes::EditorContextSetZoom(1.0f, ImVec2(600.0f, 400.0f));
    RunFrames(ImVec2(1100.0f, 750.0f), false);
}

int main()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.IniFilename = NULL;
    io.ConfigInputTrickleEventQueue = false;
    io.Fonts->AddFontDefault();
    ImNodes::CreateContext();

    ImNodes::SetNodeGridSpacePos(1, ImVec2(100.0f, 100.0f));
    ImNodes::SetNodeGridSpacePos(2, ImVec2(400.0f, 150.0f));
    RunFrames(ImVec2(1100.0f, 750.0f), false);

    TestDefaultsAreNeutral();
    TestZoomAroundTheMouse();
    TestOrthogonalLinkAroundItsNodes();
    TestShallowBendIsHovered();
    TestFrameHeaderDragsItsNodes();
    TestFrameRects();
    TestDashedLinks();
    TestPerLinkThickness();
    TestFrameBoxesOnTheMiniMap();

    ImNodes::DestroyContext();
    ImGui::DestroyContext();
    printf(g_failures == 0 ? "all checks passed\n" : "%d checks failed\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
