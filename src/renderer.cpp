#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "renderer.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace joy {
namespace {
constexpr Uint32 bufferBytes = 8 * 1024 * 1024;
void require(bool ok, const char *operation) {
  if (!ok)
    throw std::runtime_error(std::string(operation) + ": " + SDL_GetError());
}
Vertex vertex(Vec3 p, Color c) { return {p.x, p.y, p.z, c.r, c.g, c.b, c.a}; }
}  // namespace
Renderer::~Renderer() {
  if (!device_) return;
  SDL_WaitForGPUIdle(device_);
  if (worldPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, worldPipeline_);
  if (uiPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, uiPipeline_);
  if (vertices_) SDL_ReleaseGPUBuffer(device_, vertices_);
  if (upload_) SDL_ReleaseGPUTransferBuffer(device_, upload_);
  for (auto *t : {color_, depth_, msaa_, atlas_})
    if (t) SDL_ReleaseGPUTexture(device_, t);
  if (sampler_) SDL_ReleaseGPUSampler(device_, sampler_);
  SDL_ReleaseWindowFromGPUDevice(device_, window_);
  SDL_DestroyGPUDevice(device_);
}
SDL_GPUShader *Renderer::shader(const char *file, SDL_GPUShaderStage stage,
                                Uint32 uniforms, Uint32 samplers) {
  const auto path = std::filesystem::path(SDL_GetBasePath()) / "shaders" / file;
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  if (!stream) throw std::runtime_error("Missing shader: " + path.string());
  const auto size = static_cast<size_t>(stream.tellg());
  stream.seekg(0);
  std::vector<Uint8> bytes(size);
  stream.read(reinterpret_cast<char *>(bytes.data()),
              static_cast<std::streamsize>(size));
  SDL_GPUShaderCreateInfo info{};
  info.code_size = size;
  info.code = bytes.data();
  info.entrypoint = "main";
  info.format = SDL_GPU_SHADERFORMAT_SPIRV;
  info.stage = stage;
  info.num_uniform_buffers = uniforms;
  info.num_samplers = samplers;
  auto *result = SDL_CreateGPUShader(device_, &info);
  require(result != nullptr, "Create shader");
  return result;
}
void Renderer::init(SDL_Window *window, bool debug) {
  window_ = window;
  device_ = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, debug, "vulkan");
  require(device_ != nullptr, "Create Vulkan GPU device");
  require(SDL_ClaimWindowForGPUDevice(device_, window_), "Claim window");
  framesInFlight(1);
  SDL_Log("GPU backend: %s; device: %s", driver(),
          SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device_),
                                SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown"));
  samples_ =
      SDL_GPUTextureSupportsSampleCount(
          device_, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_SAMPLECOUNT_4)
          ? SDL_GPU_SAMPLECOUNT_4
          : SDL_GPU_SAMPLECOUNT_1;
  SDL_GPUBufferCreateInfo bufferInfo{};
  bufferInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
  bufferInfo.size = bufferBytes;
  vertices_ = SDL_CreateGPUBuffer(device_, &bufferInfo);
  require(vertices_ != nullptr, "Create vertices");
  SDL_GPUTransferBufferCreateInfo transfer{};
  transfer.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
  transfer.size = bufferBytes;
  upload_ = SDL_CreateGPUTransferBuffer(device_, &transfer);
  require(upload_ != nullptr, "Create upload buffer");
  auto *worldVertex = shader("world.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 1);
  auto *uiVertex = shader("ui.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 0);
  auto *worldFragment =
      shader("color.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 0);
  auto *uiFragment = shader("ui.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
  SDL_GPUVertexBufferDescription vb{};
  vb.slot = 0;
  vb.pitch = sizeof(Vertex);
  vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
  SDL_GPUVertexAttribute attributes[] = {
      {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0},
      {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 12},
      {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 28}};
  SDL_GPUColorTargetDescription target{};
  target.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
  SDL_GPUGraphicsPipelineCreateInfo pipeline{};
  pipeline.vertex_shader = worldVertex;
  pipeline.fragment_shader = worldFragment;
  pipeline.vertex_input_state = {&vb, 1, attributes, 2};
  pipeline.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
  pipeline.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
  pipeline.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
  pipeline.multisample_state.sample_count = samples_;
  pipeline.depth_stencil_state.enable_depth_test = true;
  pipeline.depth_stencil_state.enable_depth_write = true;
  pipeline.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
  pipeline.target_info.color_target_descriptions = &target;
  pipeline.target_info.num_color_targets = 1;
  pipeline.target_info.has_depth_stencil_target = true;
  pipeline.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
  worldPipeline_ = SDL_CreateGPUGraphicsPipeline(device_, &pipeline);
  require(worldPipeline_ != nullptr, "Create world pipeline");
  pipeline.vertex_shader = uiVertex;
  pipeline.fragment_shader = uiFragment;
  pipeline.vertex_input_state.num_vertex_attributes = 3;
  pipeline.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
  pipeline.depth_stencil_state = {};
  pipeline.target_info.has_depth_stencil_target = false;
  auto &blend = target.blend_state;
  blend.enable_blend = true;
  blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
  blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
  blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
  blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  uiPipeline_ = SDL_CreateGPUGraphicsPipeline(device_, &pipeline);
  require(uiPipeline_ != nullptr, "Create UI pipeline");
  for (auto *s : {worldVertex, uiVertex, worldFragment, uiFragment})
    SDL_ReleaseGPUShader(device_, s);
  font();
  world_.reserve(50000);
  ui_.reserve(30000);
}
void Renderer::vsync(bool enabled) {
  auto mode =
      enabled ? SDL_GPU_PRESENTMODE_VSYNC : SDL_GPU_PRESENTMODE_IMMEDIATE;
  if (!SDL_WindowSupportsGPUPresentMode(device_, window_, mode))
    mode = SDL_GPU_PRESENTMODE_MAILBOX;
  if (!SDL_WindowSupportsGPUPresentMode(device_, window_, mode))
    mode = SDL_GPU_PRESENTMODE_VSYNC;
  require(SDL_SetGPUSwapchainParameters(device_, window_,
                                        SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode),
          "Set presentation mode");
  presentMode_ = mode;
  SDL_Log("Presentation mode: %s", presentModeName());
}
void Renderer::framesInFlight(Uint32 count) {
  require(SDL_SetGPUAllowedFramesInFlight(device_, count),
          "Set frames in flight");
  SDL_Log("Frames in flight: %u", count);
}
void Renderer::waitForFrame() {
  require(SDL_WaitForGPUSwapchain(device_, window_), "Wait before input");
}
const char *Renderer::presentModeName() const {
  switch (presentMode_) {
    case SDL_GPU_PRESENTMODE_IMMEDIATE:
      return "immediate";
    case SDL_GPU_PRESENTMODE_MAILBOX:
      return "mailbox";
    default:
      return "vsync";
  }
}
void Renderer::font() {
  constexpr Uint32 atlasBytes = fontAtlasSize * fontAtlasSize * 4;
  HDC dc = CreateCompatibleDC(nullptr);
  if (!dc) throw std::runtime_error("Create font DC failed");
  BITMAPINFO bitmap{};
  bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bitmap.bmiHeader.biWidth = fontAtlasSize;
  bitmap.bmiHeader.biHeight = -fontAtlasSize;
  bitmap.bmiHeader.biPlanes = 1;
  bitmap.bmiHeader.biBitCount = 32;
  bitmap.bmiHeader.biCompression = BI_RGB;
  void *pixels = nullptr;
  HBITMAP dib =
      CreateDIBSection(dc, &bitmap, DIB_RGB_COLORS, &pixels, nullptr, 0);
  if (!dib) {
    DeleteDC(dc);
    throw std::runtime_error("Create font bitmap failed");
  }
  auto oldBitmap = SelectObject(dc, dib);
  std::memset(pixels, 0, atlasBytes);
  SetTextColor(dc, RGB(255, 255, 255));
  SetBkColor(dc, RGB(0, 0, 0));
  SetBkMode(dc, OPAQUE);
  // The largest current text is 94 logical pixels, or 188 pixels at 1440p.
  // Select a raster size at least as large as its target, rather than enlarge
  // the former single 36px font. All sizes share one atlas and UI draw call.
  constexpr std::array sizes = {40, 96, 192};
  int x = 0, y = 0, rowHeight = 0;
  for (size_t index = 0; index < fonts_.size(); ++index) {
    auto &font = fonts_[index];
    font.pixels = sizes[index];
    HFONT handle =
        CreateFontW(-font.pixels, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!handle) {
      SelectObject(dc, oldBitmap);
      DeleteObject(dib);
      DeleteDC(dc);
      throw std::runtime_error("Create system font failed");
    }
    auto oldFont = SelectObject(dc, handle);
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);
    for (int i = 0; i < 95; ++i) {
      wchar_t ch = static_cast<wchar_t>(i + 32);
      SIZE extent{};
      GetTextExtentPoint32W(dc, &ch, 1, &extent);
      const int width = extent.cx + 4, height = metrics.tmHeight + 4;
      if (x + width > fontAtlasSize) {
        x = 0;
        y += rowHeight;
        rowHeight = 0;
      }
      if (y + height >= fontAtlasSize - 1) {
        SelectObject(dc, oldFont);
        DeleteObject(handle);
        SelectObject(dc, oldBitmap);
        DeleteObject(dib);
        DeleteDC(dc);
        throw std::runtime_error("Font atlas capacity exceeded");
      }
      font.glyphs[i] = {x, y, width, height, static_cast<float>(extent.cx)};
      TextOutW(dc, x + 2, y + 2, &ch, 1);
      x += width;
      rowHeight = std::max(rowHeight, height);
    }
    SelectObject(dc, oldFont);
    DeleteObject(handle);
  }
  GdiFlush();
  static_cast<Uint32 *>(pixels)[fontAtlasSize * fontAtlasSize - 1] = 0xffffffff;
  SDL_GPUTextureCreateInfo tex{};
  tex.type = SDL_GPU_TEXTURETYPE_2D;
  tex.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
  tex.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
  tex.width = fontAtlasSize;
  tex.height = fontAtlasSize;
  tex.layer_count_or_depth = 1;
  tex.num_levels = 1;
  tex.sample_count = SDL_GPU_SAMPLECOUNT_1;
  atlas_ = SDL_CreateGPUTexture(device_, &tex);
  require(atlas_ != nullptr, "Create font atlas");
  SDL_GPUTransferBufferCreateInfo transfer{};
  transfer.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
  transfer.size = atlasBytes;
  auto *fontUpload = SDL_CreateGPUTransferBuffer(device_, &transfer);
  require(fontUpload != nullptr, "Create font upload");
  void *mapped = SDL_MapGPUTransferBuffer(device_, fontUpload, false);
  require(mapped != nullptr, "Map font upload");
  std::memcpy(mapped, pixels, atlasBytes);
  SDL_UnmapGPUTransferBuffer(device_, fontUpload);
  SelectObject(dc, oldBitmap);
  DeleteObject(dib);
  DeleteDC(dc);
  auto *cmd = SDL_AcquireGPUCommandBuffer(device_);
  require(cmd != nullptr, "Acquire font command");
  auto *copy = SDL_BeginGPUCopyPass(cmd);
  SDL_GPUTextureTransferInfo source{fontUpload, 0, fontAtlasSize,
                                    fontAtlasSize};
  SDL_GPUTextureRegion region{};
  region.texture = atlas_;
  region.w = fontAtlasSize;
  region.h = fontAtlasSize;
  region.d = 1;
  SDL_UploadToGPUTexture(copy, &source, &region, false);
  SDL_EndGPUCopyPass(copy);
  require(SDL_SubmitGPUCommandBuffer(cmd), "Submit font");
  require(SDL_WaitForGPUIdle(device_), "Wait font");
  SDL_ReleaseGPUTransferBuffer(device_, fontUpload);
  SDL_Log(
      "Font atlas: %dx%d; raster sizes 40/96/192 px; largest current text 188 "
      "px at 1440p",
      fontAtlasSize, fontAtlasSize);
  SDL_GPUSamplerCreateInfo sampler{};
  sampler.min_filter = SDL_GPU_FILTER_LINEAR;
  sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
  sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
  sampler.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  sampler_ = SDL_CreateGPUSampler(device_, &sampler);
  require(sampler_ != nullptr, "Create font sampler");
}
void Renderer::begin() {
  world_.clear();
  ui_.clear();
}
void Renderer::worldQuad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color) {
  for (auto p : {a, b, c, a, c, d}) world_.push_back(vertex(p, color));
}
void Renderer::room() {
  worldQuad({-14, -3.8f, -8}, {14, -3.8f, -8}, {14, -3.8f, 18},
            {-14, -3.8f, 18}, {0.055f, 0.075f, 0.09f});
  worldQuad({-14, -3.8f, 16}, {14, -3.8f, 16}, {14, 7, 16}, {-14, 7, 16},
            {0.075f, 0.10f, 0.12f});
  worldQuad({-14, -3.8f, -8}, {-14, -3.8f, 16}, {-14, 7, 16}, {-14, 7, -8},
            {0.045f, 0.065f, 0.08f});
  worldQuad({14, -3.8f, 16}, {14, -3.8f, -8}, {14, 7, -8}, {14, 7, 16},
            {0.045f, 0.065f, 0.08f});
  worldQuad({-14, 7, 16}, {14, 7, 16}, {14, 7, -8}, {-14, 7, -8},
            {0.04f, 0.055f, 0.07f});
  const Color grid{0.105f, 0.14f, 0.16f};
  for (int i = -14; i <= 14; ++i) {
    float x = static_cast<float>(i);
    worldQuad({x - 0.012f, -3.79f, -8}, {x + 0.012f, -3.79f, -8},
              {x + 0.012f, -3.79f, 16}, {x - 0.012f, -3.79f, 16}, grid);
    worldQuad({x - 0.012f, -3.8f, 15.99f}, {x + 0.012f, -3.8f, 15.99f},
              {x + 0.012f, 7, 15.99f}, {x - 0.012f, 7, 15.99f}, grid);
  }
  for (int i = -7; i <= 16; ++i) {
    float z = static_cast<float>(i);
    worldQuad({-14, -3.79f, z - 0.012f}, {14, -3.79f, z - 0.012f},
              {14, -3.79f, z + 0.012f}, {-14, -3.79f, z + 0.012f}, grid);
  }
  for (int i = -3; i <= 7; ++i) {
    float y = static_cast<float>(i);
    worldQuad({-14, y - 0.012f, 15.98f}, {14, y - 0.012f, 15.98f},
              {14, y + 0.012f, 15.98f}, {-14, y + 0.012f, 15.98f}, grid);
  }
  worldQuad({-14, -3.74f, 15.9f}, {14, -3.74f, 15.9f}, {14, -3.70f, 15.9f},
            {-14, -3.70f, 15.9f}, {0.1f, 0.55f, 0.46f});
}
void Renderer::sphere(Vec3 center, float radius, Color color) {
  auto point = [&](int longitude, int latitude) {
    const float u = 2 * pi * longitude / 24, v = pi * latitude / 16;
    const Vec3 normal{std::sin(v) * std::cos(u), std::cos(v),
                      std::sin(v) * std::sin(u)};
    const float light =
        0.38f +
        0.62f * std::max(0.0f, dot(normal, normalized({-0.4f, 0.7f, -0.6f})));
    return vertex(center + normal * radius,
                  {color.r * light, color.g * light, color.b * light, 1});
  };
  for (int y = 0; y < 16; ++y)
    for (int x = 0; x < 24; ++x) {
      const auto a = point(x, y), b = point(x + 1, y), c = point(x + 1, y + 1),
                 d = point(x, y + 1);
      for (const auto &v : {a, b, c, a, c, d}) world_.push_back(v);
    }
}
Vec2 Renderer::canvasPoint(float x, float y) const {
  int w, h;
  SDL_GetWindowSize(window_, &w, &h);
  const float scale = std::min(w / 1280.0f, h / 720.0f);
  return {(x - (w - 1280 * scale) * 0.5f) / scale,
          (y - (h - 720 * scale) * 0.5f) / scale};
}
void Renderer::uiQuad(float x, float y, float w, float h, Color color, float u0,
                      float v0, float u1, float v1) {
  const float scale = std::min(width_ / 1280.0f, height_ / 720.0f);
  auto v = [&](float px, float py, float u, float v) {
    return Vertex{
        (px * scale + (width_ - 1280 * scale) * 0.5f) / width_ * 2 - 1,
        1 - (py * scale + (height_ - 720 * scale) * 0.5f) / height_ * 2,
        0,
        color.r,
        color.g,
        color.b,
        color.a,
        u,
        v};
  };
  const auto a = v(x, y, u0, v0), b = v(x + w, y, u1, v0),
             c = v(x + w, y + h, u1, v1), d = v(x, y + h, u0, v1);
  for (const auto &vertex : {a, b, c, a, c, d}) ui_.push_back(vertex);
}
void Renderer::rect(float x, float y, float w, float h, Color c) {
  uiQuad(x, y, w, h, c, whiteUV, whiteUV, whiteUV, whiteUV);
}
void Renderer::line(float x1, float y1, float x2, float y2, float width,
                    Color c) {
  const float dx = x2 - x1, dy = y2 - y1, length = std::hypot(dx, dy);
  if (length == 0) return;
  const float nx = -dy / length * width * 0.5f, ny = dx / length * width * 0.5f;
  const float scale = std::min(width_ / 1280.0f, height_ / 720.0f);
  auto v = [&](float x, float y) {
    return vertex(
        {(x * scale + (width_ - 1280 * scale) * 0.5f) / width_ * 2 - 1,
         1 - (y * scale + (height_ - 720 * scale) * 0.5f) / height_ * 2, 0},
        c);
  };
  const auto a = v(x1 + nx, y1 + ny), b = v(x2 + nx, y2 + ny),
             d = v(x1 - nx, y1 - ny), e = v(x2 - nx, y2 - ny);
  for (auto p : {a, b, e, a, e, d}) ui_.push_back(p);
}
void Renderer::ring(float x, float y, float radius, float width, Color c) {
  for (int i = 0; i < 64; ++i) {
    const float a = 2 * pi * i / 64, b = 2 * pi * (i + 1) / 64;
    line(x + std::cos(a) * radius, y + std::sin(a) * radius,
         x + std::cos(b) * radius, y + std::sin(b) * radius, width, c);
  }
}
void Renderer::disc(float x, float y, float radius, Color color) {
  const float scale = std::min(width_ / 1280.0f, height_ / 720.0f);
  auto v = [&](float px, float py) {
    return vertex(
        {(px * scale + (width_ - 1280 * scale) * 0.5f) / width_ * 2 - 1,
         1 - (py * scale + (height_ - 720 * scale) * 0.5f) / height_ * 2, 0},
        color);
  };
  for (int i = 0; i < 32; ++i) {
    const float a = 2 * pi * i / 32, b = 2 * pi * (i + 1) / 32;
    ui_.push_back(v(x, y));
    ui_.push_back(v(x + std::cos(a) * radius, y + std::sin(a) * radius));
    ui_.push_back(v(x + std::cos(b) * radius, y + std::sin(b) * radius));
  }
}
const Renderer::Font &Renderer::fontFor(float logicalSize) const {
  const float pixels =
      logicalSize * std::min(width_ / 1280.0f, height_ / 720.0f);
  for (const auto &font : fonts_)
    if (font.pixels >= pixels) return font;
  return fonts_.back();
}
float Renderer::textWidth(std::string_view label, float size) const {
  const auto &font = fontFor(size);
  float width = 0;
  for (unsigned char ch : label)
    if (ch >= 32 && ch < 127)
      width += font.glyphs[ch - 32].advance * size / font.pixels;
  return width;
}
void Renderer::text(float x, float y, std::string_view label, float size,
                    Color color) {
  const auto &font = fontFor(size);
  const float scale = size / font.pixels;
  for (unsigned char ch : label) {
    if (ch < 32 || ch >= 127) continue;
    const auto &glyph = font.glyphs[ch - 32];
    uiQuad(x - 2 * scale, y - 2 * scale, glyph.width * scale,
           glyph.height * scale, color,
           static_cast<float>(glyph.x) / fontAtlasSize,
           static_cast<float>(glyph.y) / fontAtlasSize,
           static_cast<float>(glyph.x + glyph.width) / fontAtlasSize,
           static_cast<float>(glyph.y + glyph.height) / fontAtlasSize);
    x += glyph.advance * scale;
  }
}
void Renderer::centered(float x, float y, std::string_view label, float size,
                        Color c) {
  text(x - textWidth(label, size) * 0.5f, y, label, size, c);
}
void Renderer::resize(Uint32 w, Uint32 h) {
  for (auto **t : {&color_, &depth_, &msaa_})
    if (*t) SDL_ReleaseGPUTexture(device_, std::exchange(*t, nullptr));
  SDL_GPUTextureCreateInfo info{};
  info.type = SDL_GPU_TEXTURETYPE_2D;
  info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
  info.width = w;
  info.height = h;
  info.layer_count_or_depth = 1;
  info.num_levels = 1;
  info.sample_count = SDL_GPU_SAMPLECOUNT_1;
  info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
  color_ = SDL_CreateGPUTexture(device_, &info);
  require(color_ != nullptr, "Create color target");
  msaa_ = nullptr;
  if (samples_ != SDL_GPU_SAMPLECOUNT_1) {
    info.sample_count = samples_;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    msaa_ = SDL_CreateGPUTexture(device_, &info);
    require(msaa_ != nullptr, "Create MSAA target");
  }
  info.sample_count = samples_;
  info.format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
  info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
  depth_ = SDL_CreateGPUTexture(device_, &info);
  require(depth_ != nullptr, "Create depth target");
  targetWidth_ = w;
  targetHeight_ = h;
}
bool Renderer::render(const Camera &camera, float horizontalFov,
                      const std::filesystem::path &screenshot,
                      bool capturePresentation) {
  auto milliseconds = [](Uint64 start, Uint64 end) {
    return 1000.0 * (end - start) / SDL_GetPerformanceFrequency();
  };
  metrics_ = {};
  const auto acquireStart = SDL_GetPerformanceCounter();
  auto *cmd = SDL_AcquireGPUCommandBuffer(device_);
  require(cmd != nullptr, "Acquire frame");
  SDL_GPUTexture *swapchain = nullptr;
  Uint32 presentWidth = 0, presentHeight = 0;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window_, &swapchain,
                                             &presentWidth, &presentHeight)) {
    SDL_CancelGPUCommandBuffer(cmd);
    require(false, "Acquire swapchain");
  }
  if (!swapchain || presentWidth == 0 || presentHeight == 0) {
    SDL_CancelGPUCommandBuffer(cmd);
    return false;
  }
  const auto encodeStart = SDL_GetPerformanceCounter();
  metrics_.acquireMs = milliseconds(acquireStart, encodeStart);
  const Uint32 w = width_, h = height_;
  if (!color_ || w != targetWidth_ || h != targetHeight_) resize(w, h);
  const size_t bytes = (world_.size() + ui_.size()) * sizeof(Vertex);
  require(bytes <= bufferBytes, "Vertex capacity");
  auto *mapped =
      static_cast<Uint8 *>(SDL_MapGPUTransferBuffer(device_, upload_, true));
  require(mapped != nullptr, "Map frame upload");
  std::memcpy(mapped, world_.data(), world_.size() * sizeof(Vertex));
  std::memcpy(mapped + world_.size() * sizeof(Vertex), ui_.data(),
              ui_.size() * sizeof(Vertex));
  SDL_UnmapGPUTransferBuffer(device_, upload_);
  auto *copy = SDL_BeginGPUCopyPass(cmd);
  SDL_GPUTransferBufferLocation source{upload_, 0};
  SDL_GPUBufferRegion region{vertices_, 0, static_cast<Uint32>(bytes)};
  SDL_UploadToGPUBuffer(copy, &source, &region, true);
  SDL_EndGPUCopyPass(copy);
  SDL_GPUColorTargetInfo target{};
  target.texture = msaa_ ? msaa_ : color_;
  target.clear_color = {0.025f, 0.04f, 0.055f, 1};
  target.load_op = SDL_GPU_LOADOP_CLEAR;
  target.store_op = msaa_ ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
  target.resolve_texture = msaa_ ? color_ : nullptr;
  SDL_GPUDepthStencilTargetInfo depth{};
  depth.texture = depth_;
  depth.clear_depth = 1;
  depth.load_op = SDL_GPU_LOADOP_CLEAR;
  depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
  depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
  depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
  auto *pass = SDL_BeginGPURenderPass(cmd, &target, 1, &depth);
  require(pass != nullptr, "Begin world pass");
  SDL_BindGPUGraphicsPipeline(pass, worldPipeline_);
  SDL_GPUBufferBinding binding{vertices_, 0};
  SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
  const Vec3 r = camera.right(), u = camera.up(), f = camera.forward();
  const float focal = 1 / std::tan(radians(horizontalFov) * 0.5f);
  const float uniforms[] = {
      r.x,   r.y, r.z, 0,   u.x, u.y,   u.z,
      0,     f.x, f.y, f.z, 0,   focal, focal * static_cast<float>(w) / h,
      0.05f, 100};
  SDL_PushGPUVertexUniformData(cmd, 0, uniforms, sizeof(uniforms));
  SDL_DrawGPUPrimitives(pass, static_cast<Uint32>(world_.size()), 1, 0, 0);
  SDL_EndGPURenderPass(pass);
  target = {};
  target.texture = color_;
  target.load_op = SDL_GPU_LOADOP_LOAD;
  target.store_op = SDL_GPU_STOREOP_STORE;
  pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
  require(pass != nullptr, "Begin UI pass");
  SDL_BindGPUGraphicsPipeline(pass, uiPipeline_);
  SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
  SDL_GPUTextureSamplerBinding fontBinding{atlas_, sampler_};
  SDL_BindGPUFragmentSamplers(pass, 0, &fontBinding, 1);
  SDL_DrawGPUPrimitives(pass, static_cast<Uint32>(ui_.size()), 1,
                        static_cast<Uint32>(world_.size()), 0);
  SDL_EndGPURenderPass(pass);
  SDL_GPUBlitInfo blit{};
  blit.source.texture = color_;
  blit.source.w = w;
  blit.source.h = h;
  const double scale = std::min(static_cast<double>(presentWidth) / w,
                                static_cast<double>(presentHeight) / h);
  const auto fitWidth = static_cast<Uint32>(w * scale),
             fitHeight = static_cast<Uint32>(h * scale);
  // Swapchains are write-only. QA readback uses a temporary composition target.
  SDL_GPUTexture *composition = nullptr;
  if (capturePresentation && !screenshot.empty()) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.width = presentWidth;
    info.height = presentHeight;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.usage =
        SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    composition = SDL_CreateGPUTexture(device_, &info);
    require(composition != nullptr, "Create presentation readback target");
  }
  SDL_GPUColorTargetInfo screen{};
  screen.texture = composition ? composition : swapchain;
  screen.clear_color = {0, 0, 0, 1};
  screen.load_op = SDL_GPU_LOADOP_CLEAR;
  screen.store_op = SDL_GPU_STOREOP_STORE;
  pass = SDL_BeginGPURenderPass(cmd, &screen, 1, nullptr);
  require(pass != nullptr, "Clear presentation target");
  SDL_EndGPURenderPass(pass);
  blit.destination.texture = screen.texture;
  blit.destination.w = fitWidth;
  blit.destination.h = fitHeight;
  blit.destination.x = (presentWidth - fitWidth) / 2;
  blit.destination.y = (presentHeight - fitHeight) / 2;
  blit.load_op = SDL_GPU_LOADOP_LOAD;
  blit.filter = SDL_GPU_FILTER_LINEAR;
  SDL_BlitGPUTexture(cmd, &blit);
  if (composition) {
    SDL_GPUBlitInfo present{};
    present.source.texture = composition;
    present.source.w = presentWidth;
    present.source.h = presentHeight;
    present.destination.texture = swapchain;
    present.destination.w = presentWidth;
    present.destination.h = presentHeight;
    present.load_op = SDL_GPU_LOADOP_DONT_CARE;
    present.filter = SDL_GPU_FILTER_NEAREST;
    SDL_BlitGPUTexture(cmd, &present);
  }
  SDL_GPUTransferBuffer *readback = nullptr;
  const Uint32 captureWidth = capturePresentation ? presentWidth : w,
               captureHeight = capturePresentation ? presentHeight : h;
  if (!screenshot.empty()) {
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = captureWidth * captureHeight * 4;
    readback = SDL_CreateGPUTransferBuffer(device_, &info);
    require(readback != nullptr, "Create screenshot download");
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src{};
    src.texture = composition ? composition : color_;
    src.w = captureWidth;
    src.h = captureHeight;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{readback, 0, captureWidth, captureHeight};
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
  }
  const auto submitStart = SDL_GetPerformanceCounter();
  metrics_.encodeMs = milliseconds(encodeStart, submitStart);
  require(SDL_SubmitGPUCommandBuffer(cmd), "Submit frame");
  metrics_.submittedAt = SDL_GetPerformanceCounter();
  metrics_.submitMs = milliseconds(submitStart, metrics_.submittedAt);
  if (readback) {
    require(SDL_WaitForGPUIdle(device_), "Wait screenshot");
    void *pixels = SDL_MapGPUTransferBuffer(device_, readback, false);
    require(pixels != nullptr, "Map screenshot");
    auto *surface = SDL_CreateSurfaceFrom(
        static_cast<int>(captureWidth), static_cast<int>(captureHeight),
        SDL_PIXELFORMAT_RGBA32, pixels, static_cast<int>(captureWidth * 4));
    require(surface != nullptr, "Create screenshot surface");
    const bool saved = SDL_SaveBMP(surface, screenshot.string().c_str());
    SDL_DestroySurface(surface);
    SDL_UnmapGPUTransferBuffer(device_, readback);
    SDL_ReleaseGPUTransferBuffer(device_, readback);
    require(saved, "Save screenshot");
    SDL_Log("Screenshot: %s", screenshot.string().c_str());
  }
  if (composition) SDL_ReleaseGPUTexture(device_, composition);
  return true;
}
}  // namespace joy
