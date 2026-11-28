#pragma once
#include <SDL3/SDL.h>

#include <array>
#include <string_view>

#include "training.h"

namespace joy {
struct Color {
  float r, g, b, a = 1;
};
inline constexpr Color white{0.91f, 0.94f, 0.95f}, muted{0.48f, 0.58f, 0.64f},
    teal{0.20f, 0.91f, 0.76f}, orange{1.0f, 0.66f, 0.33f};
inline constexpr int fontAtlasSize = 2048;
inline constexpr float whiteUV = (fontAtlasSize - 0.5f) / fontAtlasSize;
struct Vertex {
  float x, y, z, r, g, b, a, u = whiteUV, v = whiteUV;
};
class Renderer {
 public:
  struct FrameMetrics {
    double acquireMs{}, encodeMs{}, submitMs{};
    Uint64 submittedAt{};
  };
  Renderer() = default;
  ~Renderer();
  Renderer(const Renderer &) = delete;
  Renderer &operator=(const Renderer &) = delete;
  void init(SDL_Window *window, bool debug);
  void vsync(bool enabled);
  void framesInFlight(Uint32 count);
  void waitForFrame();
  const FrameMetrics &frameMetrics() const { return metrics_; }
  const char *presentModeName() const;
  void resolution(int width, int height) {
    width_ = static_cast<Uint32>(width);
    height_ = static_cast<Uint32>(height);
  }
  Uint32 renderWidth() const { return width_; }
  Uint32 renderHeight() const { return height_; }
  void begin();
  void room();
  void sphere(Vec3 center, float radius, Color color);
  void rect(float x, float y, float w, float h, Color color);
  void line(float x1, float y1, float x2, float y2, float width, Color color);
  void ring(float x, float y, float radius, float width, Color color);
  void disc(float x, float y, float radius, Color color);
  void text(float x, float y, std::string_view label, float size,
            Color color = white);
  float textWidth(std::string_view label, float size) const;
  void centered(float x, float y, std::string_view label, float size,
                Color color = white);
  Vec2 canvasPoint(float x, float y) const;
  bool render(const Camera &camera, float horizontalFov,
              const std::filesystem::path &screenshot = {},
              bool capturePresentation = false);
  const char *driver() const { return SDL_GetGPUDeviceDriver(device_); }

 private:
  struct Glyph {
    int x{}, y{}, width{}, height{};
    float advance{};
  };
  struct Font {
    int pixels{};
    std::array<Glyph, 95> glyphs{};
  };
  const Font &fontFor(float logicalSize) const;
  void worldQuad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color);
  void uiQuad(float x, float y, float w, float h, Color color, float u0,
              float v0, float u1, float v1);
  void resize(Uint32 width, Uint32 height);
  SDL_GPUShader *shader(const char *file, SDL_GPUShaderStage stage,
                        Uint32 uniforms, Uint32 samplers = 0);
  void font();
  SDL_Window *window_{};
  SDL_GPUDevice *device_{};
  SDL_GPUGraphicsPipeline *worldPipeline_{}, *uiPipeline_{};
  SDL_GPUBuffer *vertices_{};
  SDL_GPUTransferBuffer *upload_{};
  SDL_GPUTexture *color_{}, *depth_{}, *msaa_{}, *atlas_{};
  SDL_GPUSampler *sampler_{};
  SDL_GPUSampleCount samples_ = SDL_GPU_SAMPLECOUNT_1;
  SDL_GPUPresentMode presentMode_ = SDL_GPU_PRESENTMODE_VSYNC;
  FrameMetrics metrics_{};
  Uint32 width_ = 1280, height_ = 720;
  Uint32 targetWidth_ = 0, targetHeight_ = 0;
  std::array<Font, 3> fonts_{};
  std::vector<Vertex> world_, ui_;
};
}  // namespace joy
