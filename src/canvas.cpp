#include "bitgui/canvas.hpp"
#include "bitgui/tooltips.hpp"
#include "bitgui/display_space.hpp"
#include "gl.hpp"

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>

namespace bitgui {
namespace {
#if BITGUI_GL_TARGET == 30
constexpr char vertexHeader[] = "#version 300 es\n#define INPUT in\n#define OUTPUT out\n";
constexpr char fragmentHeader[] = "#version 300 es\nprecision highp float;\nin vec2 uv; in vec4 tint; out vec4 pixel;\n#define SAMPLE texture\n#define PIXEL pixel\n";
#elif BITGUI_GL_TARGET == 33
constexpr char vertexHeader[] = "#version 330 core\n#define INPUT in\n#define OUTPUT out\n";
constexpr char fragmentHeader[] = "#version 330 core\nin vec2 uv; in vec4 tint; out vec4 pixel;\n#define SAMPLE texture\n#define PIXEL pixel\n";
#else
constexpr char vertexHeader[] = "#version 110\n#define INPUT attribute\n#define OUTPUT varying\n";
constexpr char fragmentHeader[] = "#version 110\nvarying vec2 uv; varying vec4 tint;\n#define SAMPLE texture2D\n#define PIXEL gl_FragColor\n";
#endif
constexpr char vertexBody[] = R"(
INPUT vec4 point;
INPUT vec4 color;
OUTPUT vec2 uv;
OUTPUT vec4 tint;
uniform vec2 viewport;
void main() {
    gl_Position = vec4(point.xy * 2.0 / viewport - 1.0, 0.0, 1.0);
    uv = point.zw;
    tint = color;
})";
constexpr char fragmentBody[] = R"(
uniform sampler2D atlas;
void main() {
    if (SAMPLE(atlas, uv).r < 0.5) discard;
    PIXEL = tint;
})";
struct Vertex { float x, y, u, v; Color color; };
struct Tile { int x, y; };
}

struct Canvas::Impl {
    inline static std::atomic<std::uint64_t> nextFontId{1};
    const std::uint64_t fontId = nextFontId.fetch_add(1, std::memory_order_relaxed);
    explicit Impl(BdfFont value) : font(std::move(value)) {}
    BdfFont font;
    Shaders gl;
    GLuint program = 0, texture = 0, buffer = 0;
#if BITGUI_GL_TARGET != 20
    PFNGLGENVERTEXARRAYSPROC genArrays = glProc<PFNGLGENVERTEXARRAYSPROC>("glGenVertexArrays");
    PFNGLBINDVERTEXARRAYPROC bindArray = glProc<PFNGLBINDVERTEXARRAYPROC>("glBindVertexArray");
    PFNGLDELETEVERTEXARRAYSPROC deleteArrays = glProc<PFNGLDELETEVERTEXARRAYSPROC>("glDeleteVertexArrays");
    PFNGLBINDSAMPLERPROC bindSampler = glProc<PFNGLBINDSAMPLERPROC>("glBindSampler");
    GLuint array = 0;
#endif
    PFNGLACTIVETEXTUREPROC activeTexture = glProc<PFNGLACTIVETEXTUREPROC>("glActiveTexture");
    GLint viewportLocation = -1;
    int atlasWidth = 0, atlasHeight = 0;
    std::unordered_map<const BdfGlyph*, Tile> tiles;
    std::vector<Vertex> vertices;
    Tooltips* tips=nullptr;
    int originY = 0;

    ~Impl() {
        if (texture) glDeleteTextures(1, &texture);
        if (buffer) gl.deleteBuffers(1, &buffer);
#if BITGUI_GL_TARGET != 20
        if (array) deleteArrays(1, &array);
#endif
        if (program) gl.deleteProgram(program);
    }

    void init() {
        program = gl.createProgram();
        auto attach = [&](GLenum type, std::string source) {
            GLuint shader = gl.stage(type, source.c_str());
            gl.attach(program, shader);
            gl.deleteShader(shader);
        };
        attach(GL_VERTEX_SHADER, std::string(vertexHeader) + vertexBody);
        attach(GL_FRAGMENT_SHADER, std::string(fragmentHeader) + fragmentBody);
        gl.bindAttribute(program, 0, "point");
        gl.bindAttribute(program, 1, "color");
        gl.link(program);
        GLint linked;
        gl.programStatus(program, GL_LINK_STATUS, &linked);
        if (!linked) {
            GLint length;
            gl.programStatus(program, GL_INFO_LOG_LENGTH, &length);
            std::string log(std::max(length, 1), '\0');
            gl.programLog(program, length, nullptr, log.data());
            throw std::runtime_error("BitGUI program link failed: " + log);
        }
        viewportLocation = gl.uniform(program, "viewport");
        gl.genBuffers(1, &buffer);
#if BITGUI_GL_TARGET != 20
        genArrays(1, &array);
#endif
        buildAtlas();
    }

    void buildAtlas() {
        int cellWidth = 1, cellHeight = 1, limit;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
        for (const auto& entry : font.glyphs) {
            cellWidth = std::max(cellWidth, entry.second.width);
            cellHeight = std::max(cellHeight, entry.second.height);
        }
        const size_t count = font.glyphs.size() + 1;
        const int columns = std::min(int(std::ceil(std::sqrt(double(count)))), limit / cellWidth);
        if (!columns || (count + columns - 1) / columns > size_t(limit / cellHeight))
            throw std::runtime_error("BDF atlas exceeds GL texture size");
        atlasWidth = columns * cellWidth;
        atlasHeight = int((count + columns - 1) / columns) * cellHeight;
        std::vector<unsigned char> pixels(size_t(atlasWidth) * atlasHeight * 4);
        pixels[0] = 255; // Solid texel used by rectangles.
        int index = 1;
        for (const auto& entry : font.glyphs) {
            const auto& glyph = entry.second;
            Tile tile{(index % columns) * cellWidth, (index / columns) * cellHeight};
            tiles.emplace(&glyph, tile);
            ++index;
            for (int row = 0; row < glyph.height; ++row) {
                for (int col = 0; col < glyph.width; ++col) {
                    const char hex = glyph.bitmap[row][col / 4];
                    const int nibble = hex <= '9' ? hex - '0' : (hex | 32) - 'a' + 10;
                    const int y = tile.y + glyph.height - 1 - row;
                    if (nibble & (8 >> (col % 4)))
                        pixels[(size_t(y) * atlasWidth + tile.x + col) * 4] = 255;
                }
            }
        }
        activeTexture(GL_TEXTURE0);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasWidth, atlasHeight, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    }

    void quad(int x, int y, int w, int h, float u, float v, float u2, float v2, Color color) {
        y += originY;
        const Vertex a{float(x), float(y), u, v, color};
        const Vertex b{float(x+w), float(y), u2, v, color};
        const Vertex c{float(x+w), float(y+h), u2, v2, color};
        const Vertex d{float(x), float(y+h), u, v2, color};
        vertices.insert(vertices.end(), {a,b,c,a,c,d});
    }
};

Canvas::Canvas(BdfFont font) : impl(std::make_unique<Impl>(std::move(font))) { impl->init(); }
Canvas::~Canvas() = default;
std::uint64_t Canvas::fontId() const { return impl->fontId; }
const BdfFont& Canvas::font() const { return impl->font; }

Tooltips* Canvas::setTooltips(Tooltips* tips) {
    auto previous=impl->tips; impl->tips=tips; return previous;
}
void Canvas::tooltip(int x,int y,int w,int h,std::string_view text) {
    if (impl->tips) impl->tips->add({x,y+impl->originY,w,h},text);
}
void Canvas::strokeTooltip(float ax,float ay,float bx,float by,float radius,std::string_view text) {
    if(impl->tips) impl->tips->addStroke(ax,ay+impl->originY,bx,by+impl->originY,radius,text);
}
void Canvas::setVerticalOrigin(int y) { impl->originY = y; }

void Canvas::line(float x1,float y1,float x2,float y2,float thickness,Color color) {
    const float length=std::hypot(x2-x1,y2-y1);
    if(length<=0 || thickness<=0) return;
    const float nx=(y1-y2)*thickness/(2*length), ny=(x2-x1)*thickness/(2*length);
    const float u=.5f/impl->atlasWidth,v=.5f/impl->atlasHeight;
    y1+=impl->originY;
    y2+=impl->originY;
    const Vertex a{x1+nx,y1+ny,u,v,color}, b{x1-nx,y1-ny,u,v,color};
    const Vertex c{x2-nx,y2-ny,u,v,color}, d{x2+nx,y2+ny,u,v,color};
    impl->vertices.insert(impl->vertices.end(),{a,b,c,a,c,d});
}

void Canvas::smoothLine(float x1, float y1, float x2, float y2, float thickness, Color color) {
    const float length = std::hypot(x2-x1, y2-y1);
    if (length <= 0 || thickness <= 0) return;
    const float dx = (x2-x1)/length, dy = (y2-y1)/length;
    const float u = .5f/impl->atlasWidth, v = .5f/impl->atlasHeight;
    y1 += impl->originY;
    y2 += impl->originY;
    // Fade across one HUD unit, centered on the edge. Slightly overlap the
    // ends so adjoining segments of a ring don't leave transparent seams.
    constexpr float halfFade = .5f;
    const float radius = thickness * .5f;
    auto corners = [&](float offset, float extension, Color tint) {
        auto point = [&](float x, float y, float along, float side) {
            return Vertex{x + dx*along - dy*side, y + dy*along + dx*side, u, v, tint};
        };
        return std::array<Vertex, 4>{point(x1,y1,-extension,offset), point(x1,y1,-extension,-offset),
                                     point(x2,y2,extension,-offset), point(x2,y2,extension,offset)};
    };
    Color clear = color;
    clear.a = 0;
    color.a *= std::min(1.f, thickness);
    const auto core = corners(std::max(0.f, radius-halfFade), 0, color);
    const auto outer = corners(radius+halfFade, 2*halfFade, clear);
    auto quad = [&](Vertex a, Vertex b, Vertex c, Vertex d) {
        impl->vertices.insert(impl->vertices.end(), {a,b,c,a,c,d});
    };
    quad(core[0], core[1], core[2], core[3]);
    for (size_t i = 0; i < core.size(); ++i) {
        const auto next = (i+1) % core.size();
        quad(outer[i], outer[next], core[next], core[i]);
    }
}

void Canvas::rect(int x, int y, int w, int h, Color color) {
    if (w <= 0 || h <= 0) return;
    float u = .5f / impl->atlasWidth, v = .5f / impl->atlasHeight;
    impl->quad(x, y, w, h, u, v, u, v, color);
}

void Canvas::glyph(const BdfGlyph& g, int x, int baseline, Color color, int scale) {
    if (!g.width || !g.height) return;
    auto tile = impl->tiles.at(&g);
    float w = float(impl->atlasWidth), h = float(impl->atlasHeight);
    impl->quad(x+g.x*scale, baseline+g.y*scale, g.width*scale, g.height*scale, tile.x/w, tile.y/h,
               (tile.x+g.width)/w, (tile.y+g.height)/h, color);
}

void Canvas::flush(const DisplaySpace& space) {
    glViewport(0, 0, space.pixelWidth, space.pixelHeight);
    flush(space.width, space.height);
}

void Canvas::flush(int width, int height) {
    auto& p = *impl;
    if (p.vertices.empty()) return;
    if (width > 0 && height > 0) {
        p.gl.use(p.program);
        p.gl.setVec2(p.viewportLocation, float(width), float(height));
        p.activeTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, p.texture);
#if BITGUI_GL_TARGET != 20
        p.bindArray(p.array);
        p.bindSampler(0, 0);
#endif
        p.gl.bindBuffer(GL_ARRAY_BUFFER, p.buffer);
        p.gl.bufferData(GL_ARRAY_BUFFER, p.vertices.size()*sizeof(Vertex), p.vertices.data(), GL_STREAM_DRAW);
        p.gl.attribute(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        p.gl.attribute(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, color)));
        p.gl.enableAttribute(0);
        p.gl.enableAttribute(1);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(p.vertices.size()));
        p.gl.disableAttribute(0);
        p.gl.disableAttribute(1);
#if BITGUI_GL_TARGET != 20
        p.bindArray(0);
#endif
        p.gl.bindBuffer(GL_ARRAY_BUFFER, 0);
        p.gl.use(0);
    }
    p.vertices.clear();
}
}
