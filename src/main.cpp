#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>

#include "renderer.h"

namespace joy {
namespace {
constexpr char appName[] = "Controller Aim Trainer";
std::ofstream logFile;
int validationErrors = 0;
void SDLCALL logOutput(void *, int category, SDL_LogPriority priority, const char *message) {
  if (priority >= SDL_LOG_PRIORITY_ERROR) ++validationErrors;
  logFile << category << " " << static_cast<int>(priority) << " " << message << '\n';
  logFile.flush();
}
std::string number(double value, int precision = 0) {
  std::ostringstream s;
  s << std::fixed << std::setprecision(precision) << value;
  return s.str();
}
std::string formatMillisecondsPerHit(double elapsed, int hits) {
  const auto milliseconds = millisecondsPerHit(elapsed, hits);
  return milliseconds ? number(*milliseconds) : "--";
}
std::string speedNumber(float value) {
  if (std::abs(value) < 0.05f) value = 0;
  return (value > 0 ? "+" : "") + number(value, 1);
}
std::int64_t currentTimestamp() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
std::string formatTimestamp(std::int64_t timestamp) {
  if (timestamp <= 0) return "--";
  const auto epoch = static_cast<std::time_t>(timestamp);
  std::tm local{};
  char text[20];
  if (localtime_s(&local, &epoch) != 0 || std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local) == 0) return "--";
  return text;
}
float axis(Sint16 value) { return value < 0 ? value / 32768.0f : value / 32767.0f; }
std::filesystem::path utf8Path(const char *value) { return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(value))); }
enum class Screen { Home, ConfirmQuit, Settings, Countdown, Playing, Paused, Results };
constexpr int mouseCpiSetting = 14, mouseSensitivitySetting = 15, settingCount = mouseSensitivitySetting + 1;
constexpr float settingTop = 152, settingStep = 25, settingHeight = 23;
constexpr float mouseHeadingY = settingTop + mouseCpiSetting * settingStep + 3;
constexpr float settingRowY(int index) { return settingTop + index * settingStep + (index >= mouseCpiSetting ? 23 : 0); }
constexpr std::array homeModes = {Mode::Gridshot, Mode::Sixshot, Mode::GlideTrack, Mode::StrafeRecover, Mode::SmallSnake, Mode::LargeSnake};
constexpr int homeSettings = static_cast<int>(homeModes.size()), homeQuit = homeSettings + 1;
constexpr int homeSmallSnake = 4, homeLargeSnake = homeSmallSnake + 1;
constexpr std::array homeRowStarts{0, 2, homeSmallSnake, homeSettings, homeQuit + 1};
constexpr float homeButtonsY = 575, homeSettingsX = 72, homeSettingsWidth = 240, homeQuitX = 334, homeQuitWidth = 160;
constexpr float quitCancelX = 458, quitExitX = 660, quitButtonY = 355, quitButtonWidth = 162;
constexpr size_t historyRowsPerPage = 8;
constexpr float historyLeft = 456, historyRight = 1208;
constexpr float pagerTop = 558, pagerWidth = 132, pagerHeight = 38, nextPageX = historyRight - pagerWidth;
constexpr float resultActionsY = 618;
struct ModeCard {
  float x, y, width;
};
constexpr float cardHeight = 118;
constexpr ModeCard modeCard(int index) { return {index % 2 == 0 ? 72.0f : 650.0f, 184.0f + index / 2 * 128.0f, index % 2 == 0 ? 550.0f : 558.0f}; }
int moveHomeSelection(int selection, int vertical, bool horizontal) {
  constexpr int rowCount = static_cast<int>(homeRowStarts.size()) - 1;
  const int row = static_cast<int>(std::upper_bound(homeRowStarts.begin(), homeRowStarts.end(), selection) - homeRowStarts.begin()) - 1;
  const int nextRow = (row + vertical + rowCount) % rowCount;
  const int width = homeRowStarts[nextRow + 1] - homeRowStarts[nextRow];
  const int column = std::min(selection - homeRowStarts[row], width - 1);
  return homeRowStarts[nextRow] + (column + horizontal) % width;
}
struct Input {
  bool up{}, down{}, left{}, right{}, confirm{}, back{}, restart{}, fire{}, click{}, fineAdjust{};
  float mouseX{}, mouseY{}, deltaX{}, deltaY{}, wheelY{};
};
class App {
 public:
  App(const std::filesystem::path &data, bool smoke, bool profile) : data_(data), historyPath_(data / "history.csv"), smoke_(smoke), profile_(profile) {}
  ~App() {
    if (pad_) SDL_CloseGamepad(pad_);
    if (audio_) SDL_DestroyAudioStream(audio_);
    renderer_.reset();
    if (window_) SDL_DestroyWindow(window_);
  }
  void init();
  int run();

 private:
  void scanPads();
  Input input();
  void update(Input &input, double seconds);
  void draw(bool capturePresentation = false);
  void drawHome();
  void drawQuitConfirmation();
  void drawSettings();
  void drawCurve();
  void drawHUD();
  void drawCrosshair(float x, float y, bool feedback = true);
  void drawPause();
  void drawResults();
  void drawHistory();
  void drawScoreGraph();
  const RoundHistory &roundHistory() const { return histories_[static_cast<size_t>(session_.mode())]; }
  size_t historyPageCount() const { return std::max(size_t{1}, (roundHistory().records.size() + historyRowsPerPage - 1) / historyRowsPerPage); }
  void loadHistory();
  void turnHistoryPage(int direction);
  void beginRound(Mode mode);
  void pause(const std::string &reason);
  void resume();
  void finish();
  void setCapture();
  void shot();
  void sound(bool hit);
  void saveSettings();
  bool applyDisplay(const Config &settings);
  void syncRenderResolution(const Config &settings);
  void changeDisplay(Config settings);
  void restoreDefaults();
  void adjust(int direction, bool fine = false);
  void backdrop(float opacity = 0.94f);
  void header(const char *section = nullptr);
  void button(int id, float x, float y, float w, const std::string &label, bool selected);
  void handleClick(Input &input);
  void smokeStep();
  void verifyInput();
  void verifyDisplay();
  void verifyAppearance();
  void verifyMouseSettings();
  void verifyTracking();
  void verifyHistory();
  void verifySnake();
  int profile();
  bool inside(float x, float y, float w, float h) const { return mouse_.x >= x && mouse_.x < x + w && mouse_.y >= y && mouse_.y < y + h; }
  std::filesystem::path data_, historyPath_;
  bool smoke_{}, profile_{}, running_ = true, pausedCountdown_ = false, focused_ = true;
  bool quitSelected_ = false;
  TriggerLatch trigger_;
  SDL_Window *window_{};
  SDL_Gamepad *pad_{};
  SDL_AudioStream *audio_{};
  std::unique_ptr<Renderer> renderer_;
  Config config_;
  Session session_;
  Camera camera_;
  Vec2 angularVelocity_{};
  std::array<RoundHistory, static_cast<size_t>(Mode::Count)> histories_;
  size_t historyPage_ = 0;
  Screen screen_ = Screen::Home;
  Screen settingsReturn_ = Screen::Home;
  int selection_ = 0, frame_ = 0, smokeShots_ = 0;
  double countdown_ = 3, hitFlash_ = 0, missFlash_ = 0, navCooldown_ = 0;
  Vec2 rawStick_{}, mouse_{};
  std::string padName_ = "No controller connected", pauseReason_, notice_;
  std::filesystem::path screenshot_;
};
void App::loadHistory() {
  histories_ = {};
  for (const auto &record : loadRecords(historyPath_)) histories_[static_cast<size_t>(record.mode)].records.push_back(record);
  for (auto &history : histories_) history.rebuildOrder();
}
void App::init() {
  config_ = loadConfig(data_ / "settings.ini");
  loadHistory();
  window_ = SDL_CreateWindow(appName, config_.resolutionWidth, config_.resolutionHeight, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!window_) throw std::runtime_error(SDL_GetError());
  SDL_SetWindowMinimumSize(window_, 960, 540);
  if (!applyDisplay(config_)) {
    config_.fullscreen = false;
    applyDisplay(config_);
  }
  renderer_ = std::make_unique<Renderer>();
  renderer_->init(window_, smoke_);
  renderer_->vsync(config_.vsync);
  syncRenderResolution(config_);
  SDL_AudioSpec spec{};
  spec.format = SDL_AUDIO_F32;
  spec.channels = 1;
  spec.freq = 48000;
  audio_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
  if (audio_)
    SDL_ResumeAudioStreamDevice(audio_);
  else
    SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Audio unavailable: %s", SDL_GetError());
  scanPads();
  session_.reset(Mode::Gridshot, config_);
  if (smoke_) {
    verifyInput();
    verifyDisplay();
    verifyAppearance();
    verifyMouseSettings();
    verifyTracking();
    verifyHistory();
    verifySnake();
  }
  SDL_Log("App initialized; settings: %s", data_.string().c_str());
}
void App::scanPads() {
  if (pad_ && !SDL_GamepadConnected(pad_)) {
    SDL_CloseGamepad(pad_);
    pad_ = nullptr;
  }
  if (!pad_) {
    int count = 0;
    auto *ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count && !pad_; ++i) pad_ = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
    if (pad_) {
      padName_ = SDL_GetGamepadName(pad_);
      SDL_Log("Controller connected: %s; rightX=%d rightY=%d rightTrigger=%d", padName_.c_str(), SDL_GamepadHasAxis(pad_, SDL_GAMEPAD_AXIS_RIGHTX),
              SDL_GamepadHasAxis(pad_, SDL_GAMEPAD_AXIS_RIGHTY), SDL_GamepadHasAxis(pad_, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    } else
      padName_ = "No controller connected";
  }
}
void App::setCapture() {
  const bool active = focused_ && (screen_ == Screen::Playing || screen_ == Screen::Countdown);
  SDL_SetWindowRelativeMouseMode(window_, active);
  if (active)
    SDL_HideCursor();
  else
    SDL_ShowCursor();
}
void App::pause(const std::string &reason) {
  if (screen_ != Screen::Playing && screen_ != Screen::Countdown) return;
  pausedCountdown_ = screen_ == Screen::Countdown;
  session_.pause();
  screen_ = Screen::Paused;
  angularVelocity_ = {};
  pauseReason_ = reason;
  selection_ = 0;
  setCapture();
}
void App::resume() {
  session_.resume();
  screen_ = pausedCountdown_ ? Screen::Countdown : Screen::Playing;
  setCapture();
}
Input App::input() {
  Input in;
  SDL_Event e;
  bool displayChanged = false;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_EVENT_QUIT)
      running_ = false;
    else if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WINDOW_MINIMIZED) {
      focused_ = false;
      pause("Window inactive");
      setCapture();
    } else if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
      focused_ = true;
      setCapture();
    } else if (e.type == SDL_EVENT_GAMEPAD_ADDED)
      scanPads();
    else if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad_ && e.gdevice.which == SDL_GetGamepadID(pad_)) {
      SDL_CloseGamepad(pad_);
      pad_ = nullptr;
      padName_ = "No controller connected";
      SDL_Log("Controller disconnected");
      pause("Controller disconnected - reconnect, then resume");
      scanPads();
    } else if (e.type == SDL_EVENT_KEY_DOWN) {
      if (e.key.repeat && !(screen_ == Screen::Settings && selection_ >= mouseCpiSetting && (e.key.key == SDLK_LEFT || e.key.key == SDLK_RIGHT))) continue;
      if (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT))) {
        Config next = config_;
        next.fullscreen = !next.fullscreen;
        changeDisplay(next);
        displayChanged = true;
        continue;
      }
      switch (e.key.key) {
        case SDLK_UP:
        case SDLK_W:
          in.up = true;
          break;
        case SDLK_DOWN:
        case SDLK_S:
          in.down = true;
          break;
        case SDLK_LEFT:
          in.left = true;
          in.fineAdjust = (e.key.mod & SDL_KMOD_SHIFT) != 0;
          break;
        case SDLK_RIGHT:
          in.right = true;
          in.fineAdjust = (e.key.mod & SDL_KMOD_SHIFT) != 0;
          break;
        case SDLK_RETURN:
        case SDLK_SPACE:
          in.confirm = true;
          break;
        case SDLK_ESCAPE:
          in.back = true;
          break;
        case SDLK_R:
          in.restart = true;
          break;
        case SDLK_F12:
          screenshot_ = data_ / "screenshot.bmp";
          break;
        default:
          break;
      }
    } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && pad_ && e.gbutton.which == SDL_GetGamepadID(pad_)) {
      switch (e.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
          in.up = true;
          break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
          in.down = true;
          break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
          in.left = true;
          break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
          in.right = true;
          break;
        case SDL_GAMEPAD_BUTTON_SOUTH:
          in.confirm = true;
          break;
        case SDL_GAMEPAD_BUTTON_EAST:
          in.back = true;
          break;
        case SDL_GAMEPAD_BUTTON_WEST:
          in.restart = true;
          break;
        case SDL_GAMEPAD_BUTTON_START:
          if (screen_ == Screen::Paused)
            in.confirm = true;
          else
            in.back = true;
          break;
        default:
          break;
      }
    } else if (e.type == SDL_EVENT_MOUSE_MOTION) {
      in.deltaX += e.motion.xrel;
      in.deltaY += e.motion.yrel;
    } else if (e.type == SDL_EVENT_MOUSE_WHEEL && screen_ == Screen::Results) {
      in.wheelY += e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
      in.click = true;
      in.fire = true;
      in.mouseX = e.button.x;
      in.mouseY = e.button.y;
    }
  }
  if (!in.click) SDL_GetMouseState(&in.mouseX, &in.mouseY);
  mouse_ = renderer_->canvasPoint(in.mouseX, in.mouseY);
  if (pad_) {
    rawStick_ = {axis(SDL_GetGamepadAxis(pad_, SDL_GAMEPAD_AXIS_RIGHTX)), axis(SDL_GetGamepadAxis(pad_, SDL_GAMEPAD_AXIS_RIGHTY))};
    const float trigger = axis(SDL_GetGamepadAxis(pad_, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    if (trigger_.update(trigger)) in.fire = true;
    const Vec2 left = {axis(SDL_GetGamepadAxis(pad_, SDL_GAMEPAD_AXIS_LEFTX)), axis(SDL_GetGamepadAxis(pad_, SDL_GAMEPAD_AXIS_LEFTY))};
    if (navCooldown_ <= 0 && screen_ != Screen::Playing && screen_ != Screen::Countdown) {
      if (left.y < -0.6f) in.up = true;
      if (left.y > 0.6f) in.down = true;
      if (left.x < -0.6f) in.left = true;
      if (left.x > 0.6f) in.right = true;
      if (in.up || in.down || in.left || in.right) navCooldown_ = 0.22;
    }
  } else
    rawStick_ = {};
  if (displayChanged) {
    in.deltaX = in.deltaY = 0;
    in.fire = in.click = false;
  }
  return in;
}
void App::beginRound(Mode mode) {
  session_.reset(mode, config_);
  camera_ = {};
  angularVelocity_ = {};
  countdown_ = 3;
  hitFlash_ = missFlash_ = 0;
  screen_ = Screen::Countdown;
  selection_ = 0;
  setCapture();
  SDL_Log("Round start: %s; duration=%d", modeName(mode), config_.duration);
}
void App::saveSettings() {
  config_.sanitize();
  if (!saveConfig(data_ / "settings.ini", config_)) {
    notice_ = "Could not save settings";
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot save settings");
  }
}
void App::syncRenderResolution(const Config &settings) {
  if (!renderer_) return;
  int w = settings.resolutionWidth, h = settings.resolutionHeight;
  if (settings.fullscreen && (!SDL_GetWindowSizeInPixels(window_, &w, &h) || w <= 0 || h <= 0)) return;
  renderer_->resolution(w, h);
}
bool App::applyDisplay(const Config &settings) {
  auto failed = [&]() {
    notice_ = "Display change failed: " + std::string(SDL_GetError());
    SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "%s", notice_.c_str());
    return false;
  };
  if (!SDL_SetWindowFullscreenMode(window_, nullptr)) return failed();
  const bool wasFullscreen = (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0;
  if (wasFullscreen != settings.fullscreen) {
    if (!SDL_SetWindowFullscreen(window_, settings.fullscreen) || !SDL_SyncWindow(window_)) return failed();
  }
  if (!settings.fullscreen) {
    if ((SDL_GetWindowFlags(window_) & SDL_WINDOW_MAXIMIZED) && !SDL_RestoreWindow(window_)) return failed();
    if (!SDL_SetWindowSize(window_, settings.resolutionWidth, settings.resolutionHeight) || !SDL_SyncWindow(window_)) return failed();
    SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
  }
  if (((SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0) != settings.fullscreen) return failed();
  syncRenderResolution(settings);
  setCapture();
  int w = 0, h = 0;
  SDL_GetWindowSizeInPixels(window_, &w, &h);
  SDL_Log(
      "Display applied: render=%dx%d; mode=%s; windowPixels=%dx%d; "
      "windowPreference=%dx%d",
      settings.fullscreen ? w : settings.resolutionWidth, settings.fullscreen ? h : settings.resolutionHeight, settings.fullscreen ? "fullscreen" : "windowed",
      w, h, settings.resolutionWidth, settings.resolutionHeight);
  return true;
}
void App::changeDisplay(Config settings) {
  settings.sanitize();
  notice_.clear();
  if (applyDisplay(settings))
    config_ = settings;
  else {
    const auto failure = notice_;
    applyDisplay(config_);
    notice_ = failure;
  }
  saveSettings();
}
void App::restoreDefaults() {
  changeDisplay(Config{});
  renderer_->vsync(config_.vsync);
}
void App::finish() {
  screen_ = Screen::Results;
  angularVelocity_ = {};
  selection_ = 0;
  historyPage_ = 0;
  setCapture();
  const auto &s = session_.stats();
  const Record record{session_.mode(), s.hits, s.shots, s.elapsed, s.tracking, currentTimestamp()};
  notice_.clear();
  if (!appendRecord(historyPath_, record)) notice_ = "Could not save this round to history.csv.";
  auto &history = histories_[static_cast<size_t>(record.mode)];
  history.records.push_back(record);
  history.rebuildOrder();
  if (isTracking(session_.mode())) {
    SDL_Log(
        "Round finished: %s; onTargetSeconds=%.3f; trackingRate=%.2f%%; "
        "activeSeconds=%.3f",
        modeName(session_.mode()), s.tracking.secondsOnTarget, s.trackingRate(), s.elapsed);
  } else {
    SDL_Log("Round finished: %s; hits=%d; shots=%d; activeSeconds=%.3f", modeName(session_.mode()), s.hits, s.shots, s.elapsed);
  }
}
void App::turnHistoryPage(int direction) {
  if (direction < 0 && historyPage_ > 0) --historyPage_;
  if (direction > 0 && historyPage_ + 1 < historyPageCount()) ++historyPage_;
}
void App::sound(bool hit) {
  if (!audio_ || config_.volume <= 0) return;
  if (SDL_GetAudioStreamQueued(audio_) > 48000 * 4 / 5) SDL_ClearAudioStream(audio_);
  std::array<float, 2400> samples{};
  const float frequency = hit ? 1000.0f : 190.0f;
  for (size_t i = 0; i < samples.size(); ++i) {
    const float t = static_cast<float>(i) / 48000;
    samples[i] = std::sin(2 * pi * frequency * t) * std::exp(-t * 90) * config_.volume * 0.2f;
  }
  SDL_PutAudioStreamData(audio_, samples.data(), static_cast<int>(sizeof(samples)));
}
void App::shot() {
  const bool hit = session_.shoot(camera_.forward());
  if (hit)
    hitFlash_ = 0.12;
  else
    missFlash_ = 0.10;
  sound(hit);
}
void App::adjust(int direction, bool fine) {
  switch (selection_) {
    case 0:
      config_.horizontalSpeed += direction * 5;
      break;
    case 1:
      config_.verticalSpeed += direction * 5;
      break;
    case 2:
      config_.deadzone += direction * 0.01f;
      break;
    case 3: {
      constexpr int count = static_cast<int>(ResponseCurve::Count);
      config_.curve = static_cast<ResponseCurve>((static_cast<int>(config_.curve) + direction + count) % count);
      break;
    }
    case 4:
      if (config_.curve != ResponseCurve::Linear) config_.curveStrength += direction * 0.05f;
      break;
    case 5:
      config_.fov += direction * 5;
      break;
    case 6:
      config_.targetScale += direction * 0.05f;
      break;
    case 7:
      config_.duration += direction * 15;
      break;
    case 8:
      config_.volume += direction * 0.05f;
      break;
    case 9:
      config_.invertY = !config_.invertY;
      break;
    case 10:
      config_.vsync = !config_.vsync;
      renderer_->vsync(config_.vsync);
      break;
    case 11: {
      if (config_.fullscreen) return;
      constexpr std::array widths = {1280, 1920, 2560};
      const int index = static_cast<int>(std::find(widths.begin(), widths.end(), config_.resolutionWidth) - widths.begin());
      Config next = config_;
      next.resolutionWidth = widths[(index + direction + 3) % 3];
      next.resolutionHeight = next.resolutionWidth * 9 / 16;
      changeDisplay(next);
      return;
    }
    case 12: {
      Config next = config_;
      next.fullscreen = !next.fullscreen;
      changeDisplay(next);
      return;
    }
    case 13: {
      constexpr int count = static_cast<int>(Crosshair::Count);
      config_.crosshair = static_cast<Crosshair>((static_cast<int>(config_.crosshair) + direction + count) % count);
      break;
    }
    case mouseCpiSetting:
      config_.mouseCpi += direction * (fine ? 1 : 50);
      break;
    case mouseSensitivitySetting:
      if (fine)
        config_.mouseCmPer360 = (std::round(config_.mouseCmPer360 * 100) + direction) / 100;
      else
        config_.mouseCmPer360 = direction > 0 ? std::floor(config_.mouseCmPer360) + 1 : std::ceil(config_.mouseCmPer360) - 1;
      break;
    default:
      break;
  }
  config_.sanitize();
  saveSettings();
}
void App::handleClick(Input &in) {
  if (!in.click) return;
  if (screen_ == Screen::Home) {
    for (int i = 0; i < homeSettings; ++i) {
      const auto card = modeCard(i);
      if (inside(card.x, card.y, card.width, cardHeight)) {
        selection_ = i;
        in.confirm = true;
        return;
      }
    }
    if (inside(homeSettingsX, homeButtonsY, homeSettingsWidth, 54)) {
      selection_ = homeSettings;
      in.confirm = true;
    } else if (inside(homeQuitX, homeButtonsY, homeQuitWidth, 54)) {
      selection_ = homeQuit;
      in.confirm = true;
    }
  } else if (screen_ == Screen::ConfirmQuit) {
    if (inside(quitCancelX, quitButtonY, quitButtonWidth, 54) || inside(quitExitX, quitButtonY, quitButtonWidth, 54)) {
      quitSelected_ = mouse_.x >= quitExitX;
      in.confirm = true;
    }
  } else if (screen_ == Screen::Settings) {
    for (int i = 0; i < settingCount; ++i)
      if (inside(72, settingRowY(i), 710, settingHeight)) {
        selection_ = i;
        adjust(mouse_.x < 625 ? -1 : 1);
      }
    if (inside(72, 620, 240, 52)) in.back = true;
    if (inside(334, 620, 220, 52)) restoreDefaults();
  } else if (screen_ == Screen::Paused) {
    for (int i = 0; i < 4; ++i)
      if (inside(440, 320 + i * 66.0f, 400, 52)) {
        selection_ = i;
        in.confirm = true;
      }
  } else if (screen_ == Screen::Results) {
    if (inside(historyLeft, pagerTop, pagerWidth, pagerHeight)) turnHistoryPage(-1);
    if (inside(nextPageX, pagerTop, pagerWidth, pagerHeight)) turnHistoryPage(1);
    if (inside(72, resultActionsY, 270, 54)) {
      selection_ = 0;
      in.confirm = true;
    }
    if (inside(366, resultActionsY, 240, 54)) {
      selection_ = 1;
      in.confirm = true;
    }
  }
}
void App::update(Input &in, double seconds) {
  angularVelocity_ = {};
  navCooldown_ -= seconds;
  hitFlash_ = std::max(0.0, hitFlash_ - seconds);
  missFlash_ = std::max(0.0, missFlash_ - seconds);
  handleClick(in);
  const int nav = (in.down ? 1 : 0) - (in.up ? 1 : 0);
  if (screen_ == Screen::Home) {
    if (!in.click) selection_ = moveHomeSelection(selection_, nav, in.left || in.right);
    if (in.back || (in.confirm && selection_ == homeQuit)) {
      screen_ = Screen::ConfirmQuit;
      quitSelected_ = false;
    } else if (in.confirm) {
      if (selection_ < homeSettings)
        beginRound(homeModes[selection_]);
      else {
        settingsReturn_ = Screen::Home;
        screen_ = Screen::Settings;
        selection_ = 0;
      }
    }
  } else if (screen_ == Screen::ConfirmQuit) {
    if (!in.click && in.left != in.right) quitSelected_ = in.right;
    if (in.back || (in.confirm && !quitSelected_)) {
      screen_ = Screen::Home;
    } else if (in.confirm) {
      running_ = false;
    }
  } else if (screen_ == Screen::Settings) {
    selection_ = (selection_ + nav + settingCount) % settingCount;
    if (in.left) adjust(-1, in.fineAdjust);
    if (in.right) adjust(1, in.fineAdjust);
    if (in.confirm && (selection_ == 3 || (selection_ >= 9 && selection_ < mouseCpiSetting))) adjust(1);
    if (in.restart) restoreDefaults();
    if (in.back) {
      screen_ = settingsReturn_;
      selection_ = 0;
      saveSettings();
    }
  } else if (screen_ == Screen::Playing || screen_ == Screen::Countdown) {
    if (in.back) {
      pause("Take a breath. Pick up where you left off.");
      return;
    }
    if (in.restart) {
      beginRound(session_.mode());
      return;
    }
    const bool tracking = isTracking(session_.mode());
    const Vec3 aimBefore = tracking ? camera_.forward() : Vec3{};
    const Vec2 stick = responseStick(rawStick_, config_.deadzone, config_.curve, config_.curveStrength);
    const auto stickMotion = camera_.turn(stick, config_.horizontalSpeed, config_.verticalSpeed, static_cast<float>(seconds), config_.invertY);
    const float mouseGain = config_.mouseDegreesPerCount();
    const auto mouseMotion = camera_.rotateDegrees({in.deltaX * mouseGain, in.deltaY * mouseGain * (config_.invertY ? 1.0f : -1.0f)});
    angularVelocity_ = angularVelocity({stickMotion.x + mouseMotion.x, stickMotion.y + mouseMotion.y}, seconds);
    if (screen_ == Screen::Countdown) {
      countdown_ -= seconds;
      if (countdown_ <= 0) {
        session_.start();
        screen_ = Screen::Playing;
      }
    } else {
      session_.tick(seconds, aimBefore, tracking ? camera_.forward() : Vec3{});
      if (session_.phase() == Phase::Finished) {
        finish();
        return;
      }
      if (in.fire && !tracking) shot();
    }
  } else if (screen_ == Screen::Paused) {
    selection_ = (selection_ + nav + 4) % 4;
    if (in.back)
      resume();
    else if (in.restart)
      beginRound(session_.mode());
    else if (in.confirm) {
      if (selection_ == 0)
        resume();
      else if (selection_ == 1)
        beginRound(session_.mode());
      else if (selection_ == 2) {
        settingsReturn_ = Screen::Paused;
        screen_ = Screen::Settings;
        selection_ = 0;
      } else {
        screen_ = Screen::Home;
        selection_ = 0;
        setCapture();
      }
    }
  } else if (screen_ == Screen::Results) {
    if (nav) selection_ = 1 - selection_;
    turnHistoryPage((in.right || in.wheelY < 0 ? 1 : 0) - (in.left || in.wheelY > 0 ? 1 : 0));
    if (in.restart || (in.confirm && selection_ == 0))
      beginRound(session_.mode());
    else if (in.back || (in.confirm && selection_ == 1)) {
      screen_ = Screen::Home;
      selection_ = 0;
    }
  }
}
void App::backdrop(float opacity) { renderer_->rect(0, 0, 1280, 720, {0.025f, 0.043f, 0.06f, opacity}); }
void App::header(const char *section) {
  auto &r = *renderer_;
  r.rect(72, 48, 4, 22, teal);
  r.text(90, 44, appName, 21, white);
  if (section) r.text(114 + r.textWidth(appName, 21), 48, section, 14, muted);
  const std::string status = pad_ ? "CONTROLLER ONLINE" : "MOUSE / KEYBOARD";
  r.rect(1005, 56, 6, 6, pad_ ? teal : orange);
  r.text(1025, 48, status, 13, muted);
  r.rect(72, 92, 1136, 1, {0.15f, 0.20f, 0.23f});
}
void App::button(int, float x, float y, float w, const std::string &label, bool selected) {
  auto &r = *renderer_;
  r.rect(x, y, w, 54, selected ? teal : Color{0.08f, 0.12f, 0.15f});
  r.centered(x + w * 0.5f, y + 12, label, 20, selected ? Color{0.025f, 0.07f, 0.065f} : white);
}
void App::drawHome() {
  auto &r = *renderer_;
  backdrop();
  header();
  r.text(72, 119, "Choose a drill", 48);
  constexpr std::array labels = {"CLICKING / SPEED",      "CLICKING / PRECISION",         "TRACKING / SMOOTHNESS",
                                 "TRACKING / REACTIVITY", "CLICKING / MICRO-CORRECTIONS", "CLICKING / LARGE TARGETS"};
  constexpr std::array descriptions = {"Switch quickly between large targets.",       "Aim precisely at six small targets.",
                                       "Stay on a target that glides and rises.",     "Stay with a target as it changes direction.",
                                       "Follow the tail with small aim corrections.", "Follow the highlighted tail on a wider grid."};
  for (int i = 0; i < homeSettings; ++i) {
    const auto [x, y, w] = modeCard(i);
    const Color accent = i % 2 == 0 ? teal : orange;
    const bool selected = selection_ == i;
    r.rect(x, y, w, cardHeight, selected ? Color{0.085f, 0.145f, 0.17f} : Color{0.05f, 0.085f, 0.11f});
    r.rect(x, y, w, 3, selected ? accent : Color{0.15f, 0.21f, 0.24f});
    r.text(x + 24, y + 13, labels[i], 13, accent);
    r.text(x + 24, y + 34, modeName(homeModes[i]), 31);
    r.text(x + 24, y + 82, descriptions[i], 16, muted);
    if (selected) r.text(x + w - 96, y + 22, "A START", 13, accent);
  }
  button(homeSettings, homeSettingsX, homeButtonsY, homeSettingsWidth, "Settings", selection_ == homeSettings);
  button(homeQuit, homeQuitX, homeButtonsY, homeQuitWidth, "Quit", selection_ == homeQuit);
  r.text(740, homeButtonsY + 4, number(config_.duration) + " SEC ROUNDS", 15, muted);
  r.text(740, homeButtonsY + 30, std::string(curveName(config_.curve)) + " INPUT / NO AIM ASSIST", 13, teal);
  r.rect(72, 644, 1136, 1, {0.15f, 0.20f, 0.23f});
  r.text(72, 666, "D-PAD / LEFT STICK  Navigate     A / ENTER  Select", 14, muted);
  const std::string name = pad_ ? padName_ : "Connect a controller at any time";
  r.text(1208 - r.textWidth(name, 14), 666, name, 14, pad_ ? teal : muted);
}
void App::drawQuitConfirmation() {
  auto &r = *renderer_;
  backdrop(0.78f);
  r.rect(408, 242, 464, 214, {0.04f, 0.075f, 0.10f});
  r.centered(640, 278, "Quit the trainer?", 32);
  button(0, quitCancelX, quitButtonY, quitButtonWidth, "Cancel", !quitSelected_);
  button(1, quitExitX, quitButtonY, quitButtonWidth, "Quit", quitSelected_);
  r.centered(640, 425, "LEFT / RIGHT  Select     A / ENTER  Confirm", 13, muted);
}
void App::drawSettings() {
  auto &r = *renderer_;
  backdrop();
  header("SETTINGS");
  r.text(72, 110, "Find your feel.", 34);
  r.text(810, 124, "INPUT MONITOR", 15, teal);
  r.text(72, mouseHeadingY, "MOUSE", 14, teal);
  r.text(566, mouseHeadingY + 2, "SHIFT + LEFT/RIGHT: FINE", 11, muted);
  constexpr std::array<const char *, settingCount> labels = {
      "Horizontal max speed", "Vertical max speed",  "Radial deadzone", "Response curve", "Curve strength", "Horizontal FOV", "Target size", "Round duration",
      "Sound volume",         "Invert vertical aim", "VSync",           "Resolution",     "Fullscreen",     "Crosshair",      "CPI",         "Sensitivity"};
  const std::string resolution = config_.fullscreen ? number(r.renderWidth()) + " x " + number(r.renderHeight())
                                                    : number(config_.resolutionWidth) + " x " + number(config_.resolutionHeight);
  const std::array<std::string, settingCount> values = {number(config_.horizontalSpeed) + " deg/s",
                                                        number(config_.verticalSpeed) + " deg/s",
                                                        number(config_.deadzone * 100) + " %",
                                                        curveName(config_.curve),
                                                        config_.curve == ResponseCurve::Linear ? "N/A" : number(config_.curveStrength * 100) + " %",
                                                        number(config_.fov) + " deg",
                                                        number(config_.targetScale * 100) + " %",
                                                        number(config_.duration) + " sec",
                                                        number(config_.volume * 100) + " %",
                                                        config_.invertY ? "ON" : "OFF",
                                                        config_.vsync ? "ON" : "OFF",
                                                        resolution,
                                                        config_.fullscreen ? "ON" : "OFF",
                                                        crosshairName(config_.crosshair),
                                                        std::to_string(config_.mouseCpi) + " CPI",
                                                        number(config_.mouseCmPer360, 2) + " cm/360"};
  for (int i = 0; i < settingCount; ++i) {
    const float y = settingRowY(i);
    const bool selected = selection_ == i, disabled = (i == 4 && config_.curve == ResponseCurve::Linear) || (i == 11 && config_.fullscreen);
    r.rect(72, y, 710, settingHeight, selected ? Color{0.09f, 0.16f, 0.18f} : Color{0.04f, 0.07f, 0.09f});
    if (selected) r.rect(72, y, 3, settingHeight, teal);
    r.text(92, y + 2, labels[i], 17, selected && !disabled ? white : muted);
    if (!disabled) r.text(559, y + 2, "<", 17, selected ? teal : muted);
    r.centered(655, y + 2, values[i], 17, selected && !disabled ? white : muted);
    if (!disabled) r.text(748, y + 2, ">", 17, selected ? teal : muted);
  }
  const float cx = 1014, cy = 234, radius = 64;
  r.ring(cx, cy, radius, 1, {0.22f, 0.3f, 0.34f});
  r.ring(cx, cy, radius * config_.deadzone, 1, orange);
  r.line(cx - radius, cy, cx + radius, cy, 1, {0.14f, 0.22f, 0.25f});
  r.line(cx, cy - radius, cx, cy + radius, 1, {0.14f, 0.22f, 0.25f});
  r.ring(cx + rawStick_.x * radius, cy + rawStick_.y * radius, 5, 4, orange);
  const auto effective = responseStick(rawStick_, config_.deadzone, config_.curve, config_.curveStrength);
  r.ring(cx + effective.x * radius, cy + effective.y * radius, 3, 3, teal);
  r.text(1115, 178, "CROSSHAIR", 11, muted);
  r.rect(1114, 204, 90, 60, {0.025f, 0.04f, 0.055f});
  drawCrosshair(1159, 234, false);
  r.text(810, 310, "RAW", 13, orange);
  r.text(940, 310, "AFTER CURVE", 13, teal);
  r.text(810, 334, "X " + number(rawStick_.x, 3) + "    Y " + number(rawStick_.y, 3), 15);
  r.text(810, 358,
         "EXPECTED H " + speedNumber(effective.x * config_.horizontalSpeed) + "   V " +
             speedNumber(effective.y * config_.verticalSpeed * (config_.invertY ? 1.0f : -1.0f)),
         14, teal);
  r.text(810, 378, "deg/s / before camera limits", 12, muted);
  drawCurve();
  r.text(72, 586,
         config_.fullscreen ? "Fullscreen uses desktop resolution. Window size is remembered." : "Size & duration apply next round. Other settings apply now.",
         14, muted);
  button(11, 72, 620, 240, "B / ESC   Back", true);
  button(12, 334, 620, 220, "Restore defaults", false);
  r.text(640, 635, "D-PAD Adjust   X Defaults   ALT+ENTER Fullscreen", 13, muted);
}
void App::drawCurve() {
  auto &r = *renderer_;
  constexpr float left = 1000, top = 438, width = 154, height = 154, bottom = top + height;
  r.text(810, 407, "RESPONSE CURVE", 13, teal);
  r.rect(left, top, width, height, {0.04f, 0.07f, 0.09f});
  for (int i = 0; i <= 4; ++i) {
    const float t = i / 4.0f;
    r.line(left, top + t * height, left + width, top + t * height, 1, {0.14f, 0.20f, 0.23f});
    r.line(left + t * width, top, left + t * width, bottom, 1, {0.14f, 0.20f, 0.23f});
  }
  r.text(left - 42, 425, "OUT %", 10, muted);
  r.text(left - 31, top, "100", 10, muted);
  r.text(left - 19, bottom - 10, "0", 10, muted);
  for (int i = 0; i <= 2; ++i) r.centered(left + i * width / 2, bottom + 6, number(i * 50), 10, muted);
  r.centered(left + width / 2, bottom + 24, "AFTER DEADZONE (%)", 11, muted);
  // Equal-scale effective-input axes preserve the geometry of circular curves.
  // curveValue is the same scalar mapping used inside responseStick.
  for (int i = 1; i <= 160; ++i) {
    const float a = (i - 1) / 160.0f, b = i / 160.0f;
    const float outA = curveValue(a, config_.curve, config_.curveStrength), outB = curveValue(b, config_.curve, config_.curveStrength);
    if (i % 6 < 3) r.line(left + a * width, bottom - a * height, left + b * width, bottom - b * height, 1.5f, muted);
    r.line(left + a * width, bottom - outA * height, left + b * width, bottom - outB * height, 2, teal);
  }
  const float raw = std::clamp(std::hypot(rawStick_.x, rawStick_.y), 0.0f, 1.0f);
  const auto afterDeadzone = linearStick(rawStick_, config_.deadzone);
  const float effective = std::clamp(std::hypot(afterDeadzone.x, afterDeadzone.y), 0.0f, 1.0f);
  const float output = curveValue(effective, config_.curve, config_.curveStrength);
  const float px = left + effective * width, py = bottom - output * height;
  r.line(px, top, px, bottom, 1, {0.75f, 0.48f, 0.22f, 0.6f});
  r.ring(px, py, 4, 3, orange);
  r.ring(815, 447, 4, 1, orange);
  r.text(828, 438, "DEADZONE " + number(config_.deadzone * 100) + "%", 11, orange);
  r.line(810, 474, 821, 474, 1.5f, muted);
  r.text(828, 465, "LINEAR REF", 11, muted);
  r.line(810, 501, 821, 501, 2, teal);
  r.text(828, 492, "CURVE", 11, teal);
  r.text(810, 528, "RAW " + number(raw * 100) + " %", 12, orange);
  r.text(810, 551, "IN  " + number(effective * 100) + " %", 12, muted);
  r.text(810, 574, "OUT " + number(output * 100) + " %", 12, teal);
  r.text(810, 604, "EQUAL AXIS SCALE", 10, muted);
}
void App::drawHUD() {
  auto &r = *renderer_;
  const auto &stats = session_.stats();
  const bool tracking = isTracking(session_.mode());
  r.rect(0, 0, 1280, 112, {0.018f, 0.03f, 0.04f, 0.88f});
  r.text(42, 24, modeName(session_.mode()), 15, teal);
  r.text(42, 53, tracking ? number(stats.tracking.secondsOnTarget, 1) + " s ON TARGET" : number(stats.hits) + " HITS", 26);
  const int remaining = static_cast<int>(std::ceil(session_.remaining()));
  const std::string time = number(remaining / 60) + ":" + (remaining % 60 < 10 ? "0" : "") + number(remaining % 60);
  r.centered(640, 17, time, 43, remaining <= 10 ? orange : white);
  r.centered(640, 75, "TIME REMAINING", 11, muted);
  const std::string accuracy = number(tracking ? stats.trackingRate() : stats.accuracy(), 1) + " %";
  r.text(1238 - r.textWidth(accuracy, 26), 28, accuracy, 26);
  const std::string rateLabel = tracking ? "TRACKING RATE" : "ACCURACY";
  r.text(1238 - r.textWidth(rateLabel, 12), 72, rateLabel, 12, muted);
  r.rect(0, 110, 1280, 2, {0.14f, 0.20f, 0.23f});
  r.rect(0, 110, static_cast<float>(1280 * session_.remaining() / (stats.elapsed + session_.remaining())), 2, teal);
  drawCrosshair(640, 360);
  r.rect(32, 574, 352, 74, {0.018f, 0.03f, 0.04f, 0.88f});
  r.text(48, 582, "CAMERA SPEED / deg/s", 12, muted);
  r.text(48, 608, "H " + speedNumber(angularVelocity_.x) + "    V " + speedNumber(angularVelocity_.y), 20, teal);
  if (isSnake(session_.mode())) r.centered(640, 620, "Shoot the highlighted tail", 18, white);
  r.text(32, 669,
         tracking ? "Keep the crosshair on the target     MENU / ESC  Pause     X / "
                    "R  Restart"
                  : "RT / CLICK  Shoot     MENU / ESC  Pause     X / R  Restart",
         14, muted);
  if (!tracking) r.text(1090, 669, formatMillisecondsPerHit(stats.elapsed, stats.hits) + " ms/hit", 13, teal);
}
void App::drawCrosshair(float x, float y, bool feedback) {
  auto &r = *renderer_;
  const Color color = feedback ? (hitFlash_ > 0 ? teal : (missFlash_ > 0 ? orange : white)) : white;
  const Color outline{0, 0, 0, 0.9f};
  switch (config_.crosshair) {
    case Crosshair::SmallCross:
      r.rect(x - 7, y - 1.5f, 14, 3, outline);
      r.rect(x - 1.5f, y - 7, 3, 14, outline);
      r.rect(x - 6, y - 0.5f, 12, 1, color);
      r.rect(x - 0.5f, y - 6, 1, 12, color);
      break;
    case Crosshair::Dot:
      r.disc(x, y, 2.5f, outline);
      r.disc(x, y, 1.5f, color);
      break;
    default:
      r.line(x - 14, y, x - 6, y, 4, outline);
      r.line(x + 6, y, x + 14, y, 4, outline);
      r.line(x, y - 14, x, y - 6, 4, outline);
      r.line(x, y + 6, x, y + 14, 4, outline);
      r.line(x - 13, y, x - 6, y, 1.5f, color);
      r.line(x + 6, y, x + 13, y, 1.5f, color);
      r.line(x, y - 13, x, y - 6, 1.5f, color);
      r.line(x, y + 6, x, y + 13, 1.5f, color);
      r.rect(x - 1, y - 1, 2, 2, color);
      break;
  }
  if (feedback && hitFlash_ > 0) {
    r.line(x - 10, y - 10, x - 5, y - 5, 2, teal);
    r.line(x + 5, y + 5, x + 10, y + 10, 2, teal);
    r.line(x + 5, y - 5, x + 10, y - 10, 2, teal);
    r.line(x - 10, y + 10, x - 5, y + 5, 2, teal);
  }
}
void App::drawPause() {
  auto &r = *renderer_;
  backdrop(0.92f);
  r.centered(640, 170, "PAUSED", 46);
  r.centered(640, 240, pauseReason_, 18, muted);
  const std::array<std::string, 4> labels = {"Resume", "Restart round", "Settings", "Return to menu"};
  for (int i = 0; i < 4; ++i) button(i, 440, 320 + i * 66.0f, 400, labels[i], selection_ == i);
  r.centered(640, 640, "D-PAD  Navigate     A  Select     B  Resume", 14, muted);
}
void App::drawResults() {
  auto &r = *renderer_;
  backdrop();
  header("ROUND COMPLETE");
  r.text(72, 121, modeName(session_.mode()), 34);
  r.text(74, 166, number(session_.stats().elapsed) + " SECOND ROUND", 16, teal);
  const auto &s = session_.stats();
  const bool tracking = isTracking(session_.mode());
  const auto &t = s.tracking;
  const std::array<std::string, 4> values =
      tracking ? std::array<std::string, 4>{number(s.trackingRate(), 1) + "%", number(t.secondsOnTarget, 2) + " s", number(t.longestStreak, 2) + " s",
                                            t.turnSeconds > 0 ? number(t.turnRate(), 1) + "%" : "--"}
               : std::array<std::string, 4>{number(s.hits), number(s.accuracy(), 1) + "%", formatMillisecondsPerHit(s.elapsed, s.hits), number(s.shots)};
  const std::array labels = tracking ? std::array{"TRACKING RATE", "TIME ON TARGET", "LONGEST STREAK", "AFTER TURN / 0.5 S"}
                                     : std::array{"TARGETS HIT", "ACCURACY", "ms/hit", "SHOTS FIRED"};
  const int cards = session_.mode() == Mode::GlideTrack ? 3 : 4;
  for (int i = 0; i < cards; ++i) {
    const float x = 72 + (i % 2) * 180.0f, y = 204 + (i / 2) * 82.0f;
    r.rect(x, y, 172, 74, {0.055f, 0.09f, 0.115f});
    r.text(x + 12, y + 6, values[i], 30, i == 0 ? teal : white);
    r.text(x + 12, y + 48, labels[i], 12, muted);
  }
  drawScoreGraph();
  drawHistory();
  button(0, 72, resultActionsY, 270, "A / R   Train again", selection_ == 0);
  button(1, 366, resultActionsY, 240, "B   Main menu", selection_ == 1);
  r.text(72, 686, notice_.empty() ? "Saved locally." : notice_, 13, notice_.empty() ? muted : orange);
}
void App::drawScoreGraph() {
  auto &r = *renderer_;
  const auto &history = roundHistory();
  const auto &timeline = history.timeline;
  constexpr float left = 122, right = 408, top = 424, bottom = 552;
  r.rect(72, 380, 352, 216, {0.045f, 0.075f, 0.095f});
  r.text(88, 393, "SCORE OVER TIME", 17);
  if (timeline.empty()) {
    r.text(88, 451, "Dated rounds will appear here.", 13, muted);
    return;
  }
  const bool tracking = isTracking(session_.mode());
  const char *unit = tracking ? "ON TARGET (%)" : "HITS";
  r.text(right - r.textWidth(unit, 11), 397, unit, 11, muted);
  const double maximum = tracking ? 100.0 : std::max(1.0, history.records[history.leaderboard.front()].score());
  for (int i = 0; i <= 2; ++i) {
    const float y = top + i * (bottom - top) / 2;
    r.line(left, y, right, y, 1, {0.15f, 0.22f, 0.27f});
    const double tick = maximum * (2 - i) / 2;
    const auto label = number(tick, tick == std::floor(tick) ? 0 : 1);
    r.text(left - r.textWidth(label, 11) - 8, y - 5, label, 11, muted);
  }
  const auto first = history.records[timeline.front()].completedAt;
  const auto last = history.records[timeline.back()].completedAt;
  const auto startLabel = formatTimestamp(first), endLabel = formatTimestamp(last);
  r.text(left, bottom + 14, startLabel, 11, muted);
  if (last != first) r.text(right - r.textWidth(endLabel, 11), bottom + 14, endLabel, 11, muted);
  Vec2 previous{};
  const size_t samples = std::min<size_t>(timeline.size(), 256);
  for (size_t i = 0; i < samples; ++i) {
    const size_t position = samples == 1 ? 0 : i * (timeline.size() - 1) / (samples - 1);
    const auto &record = history.records[timeline[position]];
    const double progress = last != first  ? static_cast<double>(record.completedAt - first) / (last - first)
                            : samples == 1 ? 0.5
                                           : static_cast<double>(i) / (samples - 1);
    const float x = left + static_cast<float>(progress) * (right - left);
    const float y = bottom - static_cast<float>(std::clamp(record.score() / maximum, 0.0, 1.0)) * (bottom - top);
    if (i > 0) r.line(previous.x, previous.y, x, y, 2, teal);
    if (samples <= 16 || i + 1 == samples) r.rect(x - 2, y - 2, 4, 4, teal);
    previous = {x, y};
  }
}
void App::drawHistory() {
  auto &r = *renderer_;
  const auto &history = roundHistory();
  const auto &records = history.records;
  r.text(historyLeft, 129, "LEADERBOARD", 22);
  const std::string total = std::to_string(records.size()) + (records.size() == 1 ? " round" : " rounds");
  r.text(historyRight - r.textWidth(total, 14), 135, total, 14, muted);
  const bool tracking = isTracking(session_.mode()), strafe = session_.mode() == Mode::StrafeRecover;
  constexpr std::array columns = {472.0f, 525.0f, 731.0f, 826.0f, 924.0f, 1018.0f, 1122.0f};
  const auto headings = tracking ? std::array{"RANK", "PLAYED (LOCAL)", "RATE", "ON TARGET", "STREAK", strafe ? "AFTER TURN" : "", "DURATION"}
                                 : std::array{"RANK", "PLAYED (LOCAL)", "HITS", "SHOTS", "ACCURACY", "ms/hit", "DURATION"};
  for (size_t col = 0; col < columns.size(); ++col) r.text(columns[col], 177, headings[col], 13, muted);
  if (records.empty()) r.text(historyLeft, 222, "No completed rounds yet.", 16, muted);
  const size_t first = historyPage_ * historyRowsPerPage;
  for (size_t row = 0; row < historyRowsPerPage && first + row < records.size(); ++row) {
    const size_t index = history.leaderboard[first + row];
    const auto &record = records[index];
    const auto &t = record.tracking;
    const std::string rank = std::to_string(first + row + 1), played = formatTimestamp(record.completedAt), duration = number(record.seconds, 1) + " s";
    const auto values = tracking ? std::array{rank,
                                              played,
                                              number(record.score(), 1) + "%",
                                              number(t.secondsOnTarget, 2) + " s",
                                              number(t.longestStreak, 2) + " s",
                                              strafe ? (t.turnSeconds > 0 ? number(t.turnRate(), 1) + "%" : "--") : std::string{},
                                              duration}
                                 : std::array{rank,
                                              played,
                                              std::to_string(record.hits),
                                              std::to_string(record.shots),
                                              number(record.shots ? 100.0 * record.hits / record.shots : 0, 1) + "%",
                                              formatMillisecondsPerHit(record.seconds, record.hits),
                                              duration};
    const float y = 202 + static_cast<float>(row) * 41;
    const bool newest = index + 1 == records.size();
    r.rect(historyLeft, y, historyRight - historyLeft, 37, newest ? Color{0.09f, 0.16f, 0.18f} : Color{0.045f, 0.075f, 0.095f});
    if (newest) r.rect(historyLeft, y, 3, 37, teal);
    for (size_t col = 0; col < columns.size(); ++col) r.text(columns[col], y + 8, values[col], 16, newest && col == 0 ? teal : white);
  }
  if (historyPageCount() > 1) {
    auto pager = [&](float x, const char *label, bool available) {
      r.rect(x, pagerTop, pagerWidth, pagerHeight, {0.06f, 0.10f, 0.13f});
      r.centered(x + pagerWidth / 2, pagerTop + 9, label, 15, available ? white : muted);
    };
    pager(historyLeft, "< Previous", historyPage_ > 0);
    pager(nextPageX, "Next >", historyPage_ + 1 < historyPageCount());
    r.centered((historyLeft + historyRight) / 2, pagerTop + 2, "Page " + std::to_string(historyPage_ + 1) + " / " + std::to_string(historyPageCount()), 16);
    r.centered((historyLeft + historyRight) / 2, pagerTop + 23, "LEFT / RIGHT or scroll to page", 12, muted);
  }
}
void App::draw(bool capturePresentation) {
  // Fullscreen follows physical desktop pixels, including monitor/DPI changes.
  syncRenderResolution(config_);
  auto &r = *renderer_;
  r.begin();
  r.room();
  Color targetColor = session_.mode() == Mode::Gridshot ? teal : Color{0.35f, 0.83f, 1};
  if (isTracking(session_.mode())) {
    targetColor = screen_ == Screen::Playing && session_.onTarget() ? Color{0.6f, 1, 0.88f} : Color{0.19f, 0.72f, 0.61f};
  }
  const auto &targets = session_.targets();
  if (isSnake(session_.mode())) {
    constexpr std::array<Color, snakeLength> tailToHead{{
        {1.000f, 0.510f, 0.551f},  // Highlighted red tail.
        {0.886f, 0.461f, 0.177f},
        {0.688f, 0.552f, 0.145f},
        {0.476f, 0.612f, 0.159f},
        {0.181f, 0.648f, 0.275f},
        {0.191f, 0.637f, 0.473f},
        {0.200f, 0.619f, 0.666f},
        {0.344f, 0.538f, 0.956f},  // Blue head.
    }};
    constexpr Color linkColor{0.49f, 0.515f, 0.535f};
    constexpr Vec3 behindCenters{0, 0, 0.02f};
    for (size_t i = 1; i < targets.size(); ++i) r.worldLineXY(targets[i - 1].position + behindCenters, targets[i].position + behindCenters, 0.09f, linkColor);
    for (size_t i = 0; i < targets.size(); ++i) {
      const auto &target = targets[i];
      r.sphere(target.position, target.radius, tailToHead[i]);
    }
  } else {
    for (const auto &target : targets) r.sphere(target.position, target.radius, targetColor);
  }
  switch (screen_) {
    case Screen::Home:
      drawHome();
      break;
    case Screen::ConfirmQuit:
      drawHome();
      drawQuitConfirmation();
      break;
    case Screen::Settings:
      drawSettings();
      break;
    case Screen::Playing:
      drawHUD();
      break;
    case Screen::Countdown:
      drawHUD();
      r.rect(0, 112, 1280, 520, {0.02f, 0.03f, 0.04f, 0.35f});
      r.centered(640, 258, number(std::ceil(countdown_)), 94, white);
      r.centered(640, 399, "GET READY", 17, teal);
      break;
    case Screen::Paused:
      drawPause();
      break;
    case Screen::Results:
      drawResults();
      break;
  }
  if (!notice_.empty() && screen_ != Screen::Results) {
    r.rect(0, 115, 1280, 36, {0.08f, 0.04f, 0.02f, 0.95f});
    r.centered(640, 121, notice_, 16, orange);
  }
  const bool rendered = r.render(camera_, config_.fov, screenshot_, capturePresentation);
  if (rendered) screenshot_.clear();
}
void App::verifyInput() {
  auto ensure = [](bool condition, const char *description) {
    if (!condition) throw std::runtime_error(std::string("Input check: ") + description);
  };
  auto key = [&](SDL_Keycode code, double dt = 0.016) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = code;
    event.key.repeat = false;
    SDL_PushEvent(&event);
    auto in = input();
    update(in, dt);
  };
  const Config original = config_;
  key(SDLK_ESCAPE);
  ensure(running_ && screen_ == Screen::ConfirmQuit && !quitSelected_, "home Escape opens the prompt with Cancel selected");
  key(SDLK_RETURN);
  ensure(running_ && screen_ == Screen::Home && selection_ == 0, "confirming the default action cancels quit");
  key(SDLK_ESCAPE);
  key(SDLK_ESCAPE);
  ensure(running_ && screen_ == Screen::Home, "Escape dismisses the quit prompt");
  auto clickAt = [&](float x, float y) {
    mouse_ = {x, y};
    Input clicked{};
    clicked.click = true;
    update(clicked, 0.016);
  };
  clickAt(homeQuitX + homeQuitWidth / 2, homeButtonsY + 24);
  ensure(running_ && screen_ == Screen::ConfirmQuit && !quitSelected_, "clicking Quit opens the same confirmation");
  clickAt(95, 241);
  ensure(screen_ == Screen::ConfirmQuit && running_, "clicks behind the prompt leave the home menu alone");
  clickAt(quitCancelX + 10, quitButtonY + 10);
  ensure(screen_ == Screen::Home && running_ && selection_ == homeQuit, "mouse Cancel restores the home selection");
  key(SDLK_RETURN);
  key(SDLK_RIGHT);
  key(SDLK_RETURN);
  ensure(!running_, "selecting and confirming Quit exits");
  running_ = true;
  screen_ = Screen::Home;
  selection_ = 0;
  SDL_Log("QUIT CONFIRMATION PASS: Escape, mouse, safe default, and explicit confirmation");
  key(SDLK_RIGHT);
  key(SDLK_RETURN);
  ensure(screen_ == Screen::Countdown && session_.mode() == Mode::Sixshot, "menu selects Sixshot");
  Input fire{};
  fire.fire = true;
  update(fire, 1);
  ensure(session_.stats().shots == 0, "countdown blocks shooting");
  key(SDLK_ESCAPE);
  const double countdown = countdown_;
  Input none{};
  update(none, 10);
  ensure(screen_ == Screen::Paused && countdown_ == countdown, "countdown pauses");
  key(SDLK_RETURN);
  update(none, 3);
  ensure(screen_ == Screen::Playing, "resume countdown enters round");
  const auto target = session_.targets()[0].position;
  camera_.yaw = std::atan2(target.x, target.z);
  camera_.pitch = std::atan2(target.y, std::hypot(target.x, target.z));
  SDL_Event click{};
  click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  click.button.button = SDL_BUTTON_LEFT;
  SDL_PushEvent(&click);
  auto clicked = input();
  update(clicked, 0.016);
  ensure(session_.stats().hits == 1 && session_.stats().shots == 1, "mouse event reaches shot and target replacement");
  key(SDLK_ESCAPE);
  const double elapsed = session_.stats().elapsed;
  update(none, 10);
  update(fire, 1);
  ensure(session_.stats().elapsed == elapsed && session_.stats().shots == 1, "paused loop ignores time and fire");
  key(SDLK_ESCAPE);
  SDL_Event focus{};
  focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  SDL_PushEvent(&focus);
  auto lost = input();
  update(lost, 1);
  ensure(screen_ == Screen::Paused, "focus loss pauses round");
  focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
  SDL_PushEvent(&focus);
  auto gained = input();
  update(gained, 0.016);
  ensure(screen_ == Screen::Paused, "focus gain requires manual resume");
  key(SDLK_RETURN);
  key(SDLK_R);
  ensure(screen_ == Screen::Countdown && session_.stats().shots == 0, "restart clears shots and starts countdown");
  update(none, 4);
  update(none, config_.duration + 1.0);
  ensure(screen_ == Screen::Results, "timer completes into results");
  ensure(angularVelocity_.x == 0 && angularVelocity_.y == 0, "results clear current angular velocity");
  key(SDLK_ESCAPE);
  key(SDLK_DOWN);
  key(SDLK_DOWN);
  key(SDLK_DOWN);
  key(SDLK_RETURN);
  ensure(screen_ == Screen::Settings, "menu reaches settings");
  key(SDLK_RIGHT);
  ensure(std::abs(loadConfig(data_ / "settings.ini").horizontalSpeed - std::min(original.horizontalSpeed + 5, 900.0f)) < 0.001f,
         "horizontal max speed increases by five and persists to disk");
  key(SDLK_DOWN);
  key(SDLK_LEFT);
  ensure(std::abs(loadConfig(data_ / "settings.ini").verticalSpeed - std::max(original.verticalSpeed - 5, 30.0f)) < 0.001f,
         "vertical max speed decreases by five and persists to disk");
  key(SDLK_UP);
  config_.curve = ResponseCurve::Linear;
  config_.curveStrength = 0.5f;
  key(SDLK_DOWN);
  key(SDLK_DOWN);
  key(SDLK_DOWN);
  key(SDLK_RIGHT);
  ensure(selection_ == 3 && config_.curve == ResponseCurve::SlowStart, "keyboard selects next response curve");
  key(SDLK_DOWN);
  key(SDLK_RIGHT);
  auto savedCurve = loadConfig(data_ / "settings.ini");
  ensure(savedCurve.curve == ResponseCurve::SlowStart && std::abs(savedCurve.curveStrength - 0.55f) < 0.001f,
         "curve selection and strength save through settings UI");
  key(SDLK_UP);
  key(SDLK_LEFT);
  key(SDLK_DOWN);
  key(SDLK_RIGHT);
  ensure(config_.curve == ResponseCurve::Linear && std::abs(config_.curveStrength - 0.55f) < 0.001f, "Linear ignores strength adjustments and retains value");
  mouse_ = {700, settingTop + 3 * settingStep + 10};
  Input settingClick{};
  settingClick.click = true;
  update(settingClick, 0.016);
  ensure(selection_ == 3 && config_.curve == ResponseCurve::SlowStart, "mouse curve row selects next curve");
  mouse_ = {700, settingTop + 4 * settingStep + 10};
  update(settingClick, 0.016);
  ensure(selection_ == 4 && std::abs(config_.curveStrength - 0.60f) < 0.001f, "mouse strength row changes curve strength");
  key(SDLK_R);
  ensure(config_.curve == ResponseCurve::Linear && config_.curveStrength == 0.5f, "restore defaults resets curve and strength");
  selection_ = 0;
  key(SDLK_UP);
  ensure(selection_ == mouseSensitivitySetting, "settings navigation wraps to the final mouse sensitivity row");
  key(SDLK_DOWN);
  ensure(selection_ == 0, "settings navigation wraps to first row");
  key(SDLK_ESCAPE);
  ensure(screen_ == Screen::Home, "back exits settings");
  config_ = original;
  saveSettings();
  session_.reset(Mode::Gridshot, config_);
  camera_ = {};
  selection_ = 0;
  focused_ = true;
  setCapture();
  SDL_Log(
      "INPUT PASS: menu, countdown, shoot, pause, focus, restart, results, "
      "settings persistence");
  // SDL's in-process virtual device exercises the real gamepad event/axis path.
  // It neither installs a driver nor modifies the user's physical controller.
  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
  desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
  desc.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
  desc.button_mask = (1u << SDL_GAMEPAD_BUTTON_COUNT) - 1;
  desc.name = "Aim trainer input verification";
  const auto virtualId = SDL_AttachVirtualJoystick(&desc);
  ensure(virtualId != 0, "attach virtual gamepad");
  SDL_UpdateJoysticks();
  auto *virtualJoystick = SDL_OpenJoystick(virtualId);
  ensure(virtualJoystick != nullptr, "open virtual joystick");
  auto *physicalPad = pad_;
  pad_ = SDL_OpenGamepad(virtualId);
  ensure(pad_ != nullptr, "open virtual gamepad");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
  config_.horizontalSpeed = 360;
  config_.verticalSpeed = 240;
  config_.deadzone = 0.1f;
  config_.invertY = false;
  config_.curve = ResponseCurve::Linear;
  beginRound(Mode::Gridshot);
  session_.start();
  screen_ = Screen::Playing;
  trigger_ = TriggerLatch{};
  auto pump = [&](double dt = 0.016) {
    SDL_UpdateJoysticks();
    auto in = input();
    update(in, dt);
  };
  pump();
  camera_ = {};
  struct CurveCheck {
    ResponseCurve curve;
    float expectedSpeed;
    const char *screenshot;
  };
  const std::array<CurveCheck, 5> curveChecks = {{{ResponseCurve::Linear, 90, "10-curve-linear.bmp"},
                                                  {ResponseCurve::SlowStart, 11.431499f, "11-curve-slow-start.bmp"},
                                                  {ResponseCurve::QuickStart, 238.117618f, "12-curve-quick-start.bmp"},
                                                  {ResponseCurve::S, 4.390244f, "13-curve-s.bmp"},
                                                  {ResponseCurve::ReverseS, 155.43545f, "14-curve-reverse-s.bmp"}}};
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTX,
                             10649);  // raw ~= .325; after deadzone ~= .25
  for (const auto &test : curveChecks) {
    config_.curve = test.curve;
    config_.curveStrength = 1;
    camera_ = {};
    pump(0.1);
    ensure(std::abs(angularVelocity_.x - test.expectedSpeed) < 0.05f && angularVelocity_.y == 0,
           "selected curve changes actual camera velocity through virtual stick");
    screen_ = Screen::Settings;
    selection_ = 3;
    setCapture();
    screenshot_ = data_ / test.screenshot;
    draw();
    screen_ = Screen::Playing;
    setCapture();
  }
  config_.curve = ResponseCurve::SlowStart;
  config_.curveStrength = 1;
  camera_ = {};
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTX, 10813);
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTY, 14417);
  pump(0.1);
  ensure(std::abs(angularVelocity_.x - 28.938513f) < 0.03f && std::abs(angularVelocity_.y + 25.723122f) < 0.03f,
         "circular radial mapping preserves diagonal direction in actual "
         "gamepad path");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTY, 0);
  // Real gamepad D-pad events also drive curve selection and strength controls.
  screen_ = Screen::Settings;
  selection_ = 3;
  setCapture();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
  pump();
  ensure(config_.curve == ResponseCurve::QuickStart, "gamepad D-pad selects curve");
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false);
  pump();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
  pump();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false);
  pump();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
  pump();
  ensure(selection_ == 4 && std::abs(config_.curveStrength - 0.95f) < 0.001f, "gamepad D-pad adjusts strength");
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_LEFT, false);
  pump();
  selection_ = 13;
  config_.crosshair = Crosshair::Original;
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
  pump();
  ensure(config_.crosshair == Crosshair::SmallCross, "gamepad D-pad selects small crosshair");
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false);
  pump();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
  pump();
  ensure(config_.crosshair == Crosshair::Dot && loadConfig(data_ / "settings.ini").crosshair == Crosshair::Dot, "gamepad A selects and saves dot crosshair");
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
  pump();
  config_.curve = ResponseCurve::Linear;
  config_.mouseCpi = Config{}.mouseCpi;
  config_.mouseCmPer360 = Config{}.mouseCmPer360;
  screen_ = Screen::Playing;
  camera_ = {};
  setCapture();
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTX, 18022);
  pump(0.1);
  ensure(std::abs(camera_.yaw - radians(18)) < radians(0.1f), "virtual half-stick gives expected angular velocity");
  ensure(std::abs(angularVelocity_.x - 180) < 0.1f && angularVelocity_.y == 0, "HUD receives measured half-stick velocity");
  screenshot_ = data_ / "09-angular-velocity.bmp";
  draw();
  Input mouseMotion{};
  mouseMotion.deltaX = 25;
  mouseMotion.deltaY = -10;
  update(mouseMotion, 0.02);
  ensure(std::abs(angularVelocity_.x - 251.4375f) < 0.1f && std::abs(angularVelocity_.y - 28.575f) < 0.01f,
         "measured velocity combines actual mouse and stick rotation");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTX, 0);
  pump();
  ensure(angularVelocity_.x == 0 && angularVelocity_.y == 0, "releasing stick clears velocity next frame");
  // Use only the normal event loop here, without the test pump's explicit
  // SDL_UpdateJoysticks, to check that fresh axis state is used this frame.
  for (const Sint16 value : {Sint16{32767}, Sint16{0}, Sint16{-32768}, Sint16{0}}) {
    ensure(SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTX, value), "set step-response axis");
    const float before = camera_.yaw;
    auto current = input();
    update(current, 1.0 / 144.0);
    const float expected = value > 0 ? 360.0f : value < 0 ? -360.0f : 0.0f;
    ensure(std::abs(angularVelocity_.x - expected) < 0.01f,
           "normal event loop applies stick start/stop/reversal in current "
           "update");
    ensure(std::abs(camera_.yaw - before - radians(expected / 144.0f)) < radians(0.001f), "camera displacement follows current stick without residual motion");
  }
  SDL_Log(
      "INPUT RESPONSE PASS: normal poll applies virtual stick start, stop and "
      "reversal in the current update; physical "
      "device latency unmeasured");
  camera_ = {0, radians(84)};
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTY, -32768);
  pump(0.1);
  ensure(std::abs(angularVelocity_.y - 10) < 0.01f, "HUD measures partial movement into pitch limit");
  pump(0.1);
  ensure(angularVelocity_.y == 0, "held stick at pitch limit displays zero");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTY, 0);
  pump();
  const auto aim = session_.targets()[0].position;
  camera_.yaw = std::atan2(aim.x, aim.z);
  camera_.pitch = std::atan2(aim.y, std::hypot(aim.x, aim.z));
  // Signed virtual joystick values map to the gamepad trigger's unsigned travel.
  constexpr Sint16 shallowPress = -9830, partialRelease = -19661;  // About 35% and 20% travel.
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, shallowPress);
  pump();
  ensure(session_.stats().shots == 1 && session_.stats().hits == 1, "shallow virtual trigger press fires and hits");
  for (int i = 0; i < 10; ++i) pump();
  ensure(session_.stats().shots == 1, "holding virtual trigger does not repeat");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, partialRelease);
  pump();
  ensure(session_.stats().shots == 1, "partial release does not fire");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, shallowPress);
  pump();
  ensure(session_.stats().shots == 2, "partial release and repress fires again");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTX, 32767);
  pump();
  ensure(std::abs(angularVelocity_.x - 360) < 0.01f, "full-stick measured speed matches configured maximum");
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_START, true);
  pump();
  ensure(screen_ == Screen::Paused, "controller Menu pauses");
  ensure(angularVelocity_.x == 0 && angularVelocity_.y == 0, "pause clears velocity despite held stick");
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_START, false);
  pump();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
  pump();
  ensure(screen_ == Screen::Playing, "controller A resumes");
  ensure(angularVelocity_.x == 0, "resume does not reuse old velocity");
  pump(0.1);
  ensure(std::abs(angularVelocity_.x - 360) < 0.01f, "resume measures only current frame motion");
  Input restart{};
  restart.restart = true;
  update(restart, 0.016);
  ensure(screen_ == Screen::Countdown && angularVelocity_.x == 0 && angularVelocity_.y == 0, "restart excludes camera reset from measurement");
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHTX, 0);
  SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
  pump();
  const auto tap = [&](SDL_GamepadButton button) {
    ensure(SDL_SetJoystickVirtualButton(virtualJoystick, button, true), "press virtual gamepad button");
    pump();
    ensure(SDL_SetJoystickVirtualButton(virtualJoystick, button, false), "release virtual gamepad button");
    pump();
  };
  for (const auto mode : {Mode::SmallSnake, Mode::LargeSnake}) {
    screen_ = Screen::Home;
    selection_ = 0;
    setCapture();
    tap(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    tap(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    if (mode == Mode::LargeSnake) tap(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    tap(SDL_GAMEPAD_BUTTON_SOUTH);
    ensure(screen_ == Screen::Countdown && session_.mode() == mode, "gamepad selects each Snake card with D-pad and A");
    pump(3);
    const auto snakeTail = session_.targets().front().position;
    camera_.yaw = std::atan2(snakeTail.x, snakeTail.z);
    camera_.pitch = std::atan2(snakeTail.y, std::hypot(snakeTail.x, snakeTail.z));
    ensure(SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, shallowPress), "press virtual trigger for Snake");
    pump();
    ensure(session_.stats().hits == 1 && session_.stats().shots == 1, "virtual RT hits the Snake tail and advances it");
    ensure(SDL_SetJoystickVirtualAxis(virtualJoystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768), "release virtual trigger after Snake");
    pump();
  }
  SDL_Log("SNAKE GAMEPAD PASS: D-pad/A entry and RT tail hit in both modes");
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
  pump();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false);
  pump();
  SDL_SetJoystickVirtualButton(virtualJoystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
  pump();
  ensure(screen_ == Screen::Countdown && session_.mode() == Mode::GlideTrack, "gamepad selects Glide Track");
  pump(3);
  pump(0.01);
  ensure(session_.onTarget() && session_.stats().tracking.secondsOnTarget > 0, "Glide Track scores without holding the trigger");
  SDL_CloseJoystick(virtualJoystick);
  ensure(SDL_DetachVirtualJoystick(virtualId), "detach virtual gamepad");
  pump();
  ensure(screen_ == Screen::Paused, "controller removal pauses round");
  if (pad_) SDL_CloseGamepad(pad_);
  pad_ = physicalPad;
  scanPads();
  config_ = original;
  session_.reset(Mode::Gridshot, config_);
  camera_ = {};
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_Log(
      "GAMEPAD PASS: linear axis, trigger press/hold/release, Menu/A buttons, "
      "disconnect pause");
  SDL_Log(
      "VELOCITY PASS: measured axes, mouse + stick, release, pitch clamp, "
      "pause, resume, restart, results");
  SDL_Log(
      "CURVE PASS: five actual gamepad velocities, radial diagonal, "
      "keyboard/mouse/gamepad settings, strength, "
      "defaults, persistence");
}
void App::verifyDisplay() {
  auto ensure = [](bool ok, const char *description) {
    if (!ok) throw std::runtime_error(std::string("Display check: ") + description);
  };
  const Config original = config_;
  Config base = config_;
  base.resolutionWidth = 1920;
  base.resolutionHeight = 1080;
  base.fullscreen = false;
  changeDisplay(base);
  screen_ = Screen::Settings;
  selection_ = 11;
  setCapture();
  auto key = [&](SDL_Keycode code, SDL_Keymod mod = SDL_KMOD_NONE, bool repeat = false) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = code;
    event.key.mod = mod;
    event.key.repeat = repeat;
    SDL_PushEvent(&event);
    auto in = input();
    update(in, 0);
    return in;
  };
  auto snapshot = [&](const char *filename, int width, int height, bool presented = false) {
    screenshot_ = data_ / filename;
    if (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) {
      SDL_RestoreWindow(window_);
      SDL_SyncWindow(window_);
    }
    for (int i = 0; i < 10 && !screenshot_.empty(); ++i) {
      draw(presented);
      if (!screenshot_.empty()) SDL_Delay(10);
    }
    ensure(screenshot_.empty(), "GPU produced a frame after window change");
    auto *surface = SDL_LoadBMP((data_ / filename).string().c_str());
    ensure(surface != nullptr, "read back screenshot");
    const bool sizeMatches = surface->w == width && surface->h == height;
    if (presented) {
      Uint8 red = 255, green = 255, blue = 255, alpha = 0;
      ensure(SDL_ReadSurfacePixel(surface, width / 2, 0, &red, &green, &blue, &alpha), "read letterbox pixel");
      ensure(red == 0 && green == 0 && blue == 0, "presentation clears letterbox to black");
    }
    SDL_DestroySurface(surface);
    ensure(sizeMatches, "actual screenshot matches selected render resolution");
  };
  auto desktopPixels = [&]() {
    const auto *mode = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window_));
    ensure(mode != nullptr, "read desktop display mode");
    const int width = static_cast<int>(std::lround(mode->w * mode->pixel_density)), height = static_cast<int>(std::lround(mode->h * mode->pixel_density));
    int w = 0, h = 0;
    ensure(SDL_GetWindowSizeInPixels(window_, &w, &h), "read fullscreen window pixels");
    ensure(w == width && h == height, "borderless window matches desktop physical pixels");
    return std::pair{width, height};
  };
  snapshot("16-display-1080p.bmp", 1920, 1080);
  key(SDLK_RIGHT);
  ensure(config_.resolutionWidth == 2560 && config_.resolutionHeight == 1440, "resolution row applies 1440p");
  ensure(loadConfig(data_ / "settings.ini").resolutionWidth == 2560, "resolution row saves to disk");
  snapshot("17-display-1440p.bmp", 2560, 1440);
  auto in = key(SDLK_RETURN, SDL_KMOD_LALT);
  ensure(!in.confirm && config_.fullscreen && selection_ == 11 && config_.resolutionWidth == 2560,
         "left Alt+Enter enters fullscreen without confirming resolution row");
  ensure((SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) && SDL_GetWindowFullscreenMode(window_) == nullptr,
         "actual fullscreen uses desktop borderless mode");
  ensure(loadConfig(data_ / "settings.ini").fullscreen, "hotkey persists fullscreen state");
  key(SDLK_RETURN, SDL_KMOD_LALT, true);
  ensure(config_.fullscreen, "repeated Alt+Enter is ignored");
  const auto [desktopWidth, desktopHeight] = desktopPixels();
  snapshot("19-fullscreen-desktop-from-1440p.bmp", desktopWidth, desktopHeight);
  key(SDLK_LEFT);
  key(SDLK_RIGHT);
  key(SDLK_RETURN);
  mouse_ = {700, settingTop + 11 * settingStep + 10};
  Input fullscreenClick{};
  fullscreenClick.click = true;
  update(fullscreenClick, 0);
  ensure(config_.fullscreen && config_.resolutionWidth == 2560 && loadConfig(data_ / "settings.ini").resolutionWidth == 2560,
         "fullscreen resolution row ignores keyboard/confirm/mouse without "
         "changing window preference");
  key(SDLK_RETURN, SDL_KMOD_RALT);
  ensure(!config_.fullscreen && !(SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN), "right Alt+Enter restores windowed mode");
  int w = 0, h = 0;
  SDL_GetWindowSize(window_, &w, &h);
  ensure(w == 2560 && h == 1440, "windowed restore uses the selected dimensions");
  // Wrap in both directions, then verify 720p -> desktop -> 720p.
  key(SDLK_RIGHT);
  ensure(config_.resolutionWidth == 1280 && config_.resolutionHeight == 720, "right wraps 1440p to 720p");
  snapshot("33-display-720p.bmp", 1280, 720);
  key(SDLK_LEFT);
  ensure(config_.resolutionWidth == 2560, "left wraps 720p to 1440p");
  key(SDLK_RIGHT);
  key(SDLK_RETURN, SDL_KMOD_LALT);
  ensure(config_.fullscreen && config_.resolutionWidth == 1280, "720p preference survives fullscreen entry");
  snapshot("34-fullscreen-desktop-from-720p.bmp", desktopWidth, desktopHeight);
  const auto savedFullscreen = loadConfig(data_ / "settings.ini");
  ensure(savedFullscreen.fullscreen && savedFullscreen.resolutionWidth == 1280 && savedFullscreen.resolutionHeight == 720,
         "fullscreen saves 720p window preference rather than desktop size");
  key(SDLK_RETURN, SDL_KMOD_RALT);
  SDL_GetWindowSize(window_, &w, &h);
  ensure(!config_.fullscreen && w == 1280 && h == 720, "fullscreen restores 720p client dimensions");
  snapshot("35-restored-720p.bmp", 1280, 720);
  key(SDLK_RIGHT);
  ensure(config_.resolutionWidth == 1920, "720p cycles to 1080p");
  key(SDLK_F11);
  ensure(config_.fullscreen, "F11 retains fullscreen compatibility");
  snapshot("18-fullscreen-desktop-from-1080p.bmp", desktopWidth, desktopHeight);
  key(SDLK_F11);
  ensure(!config_.fullscreen, "F11 also restores windowed mode");
  SDL_GetWindowSize(window_, &w, &h);
  ensure(w == 1920 && h == 1080, "F11 restores remembered 1080p window");
  selection_ = 12;
  key(SDLK_RETURN);
  ensure(config_.fullscreen, "fullscreen settings row enables fullscreen");
  key(SDLK_RETURN);
  ensure(!config_.fullscreen, "fullscreen settings row disables fullscreen");
  // The same scaled coordinates used for physical mouse events reach the row.
  SDL_SetWindowSize(window_, 1000, 700);
  SDL_SyncWindow(window_);
  const auto center = renderer_->canvasPoint(500, 350), bar = renderer_->canvasPoint(500, 0);
  ensure(std::abs(center.x - 640) < 0.001f && std::abs(center.y - 360) < 0.001f && bar.y < 0, "letterboxed window has correct center and excludes black bars");
  snapshot("20-letterbox-presented.bmp", 1000, 700, true);
  constexpr float scale = 1000.0f / 1280;
  mouse_ = renderer_->canvasPoint(700 * scale, (700 - 720 * scale) / 2 + (settingTop + 11 * settingStep + 10) * scale);
  Input clicked{};
  clicked.click = true;
  update(clicked, 0);
  ensure(selection_ == 11 && config_.resolutionWidth == 2560, "mouse hit testing after resize adjusts resolution row");
  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
  desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
  desc.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
  desc.button_mask = (1u << SDL_GAMEPAD_BUTTON_COUNT) - 1;
  desc.name = "Aim trainer display verification";
  const auto id = SDL_AttachVirtualJoystick(&desc);
  ensure(id != 0, "attach display test controller");
  SDL_UpdateJoysticks();
  auto *joystick = SDL_OpenJoystick(id);
  ensure(joystick != nullptr, "open display test joystick");
  auto *physical = pad_;
  pad_ = SDL_OpenGamepad(id);
  ensure(pad_ != nullptr, "open display test gamepad");
  auto press = [&](SDL_GamepadButton button) {
    SDL_SetJoystickVirtualButton(joystick, button, true);
    SDL_UpdateJoysticks();
    auto down = input();
    update(down, 0);
    SDL_SetJoystickVirtualButton(joystick, button, false);
    SDL_UpdateJoysticks();
    auto up = input();
    update(up, 0);
  };
  press(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
  ensure(config_.resolutionWidth == 1280, "gamepad selects 720p resolution");
  press(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
  ensure(selection_ == 12, "gamepad selects fullscreen row");
  press(SDL_GAMEPAD_BUTTON_SOUTH);
  ensure(config_.fullscreen, "gamepad enables fullscreen");
  ensure(renderer_->renderWidth() == static_cast<Uint32>(desktopWidth) && renderer_->renderHeight() == static_cast<Uint32>(desktopHeight),
         "gamepad fullscreen renders at desktop pixels");
  press(SDL_GAMEPAD_BUTTON_DPAD_UP);
  press(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
  ensure(config_.resolutionWidth == 1280, "gamepad cannot reduce fullscreen resolution");
  press(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
  press(SDL_GAMEPAD_BUTTON_SOUTH);
  ensure(!config_.fullscreen, "gamepad disables fullscreen");
  SDL_GetWindowSize(window_, &w, &h);
  ensure(w == 1280 && h == 720, "gamepad restores 720p window");
  SDL_CloseJoystick(joystick);
  ensure(SDL_DetachVirtualJoystick(id), "detach display test controller");
  auto removed = input();
  update(removed, 0);
  if (pad_) SDL_CloseGamepad(pad_);
  pad_ = physical;
  scanPads();
  key(SDLK_R);
  ensure(!config_.fullscreen && config_.resolutionWidth == 1920, "defaults restore 1080p windowed");
  config_ = original;
  ensure(applyDisplay(config_), "restore initial display after checks");
  saveSettings();
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_Log(
      "DISPLAY PASS: 720p/1080p/1440p windows; native desktop fullscreen from "
      "all three; disabled fullscreen "
      "resolution; Alt+Enter both sides/repeat/consume; F11; remembered window "
      "restore/persistence; letterbox pixels; "
      "keyboard/mouse/gamepad; defaults");
}
void App::verifyAppearance() {
  auto ensure = [](bool ok, const char *description) {
    if (!ok) throw std::runtime_error(std::string("Appearance check: ") + description);
  };
  const Config original = config_;
  screen_ = Screen::Settings;
  selection_ = 13;
  config_.crosshair = Crosshair::Original;
  setCapture();
  auto key = [&](SDL_Keycode code) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = code;
    SDL_PushEvent(&event);
    auto in = input();
    update(in, 0);
  };
  key(SDLK_LEFT);
  ensure(config_.crosshair == Crosshair::Dot, "keyboard wraps crosshair backwards");
  key(SDLK_RETURN);
  ensure(config_.crosshair == Crosshair::Original, "confirm cycles crosshair forwards");
  mouse_ = {700, settingTop + 13 * settingStep + 10};
  Input click{};
  click.click = true;
  update(click, 0);
  ensure(config_.crosshair == Crosshair::SmallCross && loadConfig(data_ / "settings.ini").crosshair == Crosshair::SmallCross,
         "mouse selects and saves small crosshair");
  key(SDLK_R);
  ensure(config_.crosshair == Crosshair::Original, "restore defaults returns original crosshair");
  auto snapshot = [&](const std::string &name) {
    screenshot_ = data_ / name;
    if (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) {
      SDL_RestoreWindow(window_);
      SDL_SyncWindow(window_);
    }
    for (int i = 0; i < 10 && !screenshot_.empty(); ++i) {
      draw();
      if (!screenshot_.empty()) SDL_Delay(10);
    }
    ensure(screenshot_.empty(), "GPU produced appearance screenshot");
  };
  int shot = 21;
  for (int width : {1920, 2560}) {
    Config next = config_;
    next.resolutionWidth = width;
    next.resolutionHeight = width == 1920 ? 1080 : 1440;
    next.fullscreen = false;
    next.duration = 60;
    changeDisplay(next);
    session_.reset(Mode::Gridshot, config_);
    session_.start();
    camera_ = {};
    hitFlash_ = missFlash_ = 0;
    const auto suffix = width == 1920 ? "-1080p.bmp" : "-1440p.bmp";
    for (const auto style : {Crosshair::Original, Crosshair::SmallCross, Crosshair::Dot}) {
      config_.crosshair = style;
      screen_ = Screen::Playing;
      const std::string name = number(shot++) + "-crosshair-" + number(static_cast<int>(style)) + suffix;
      snapshot(name);
      auto *surface = SDL_LoadBMP((data_ / name).string().c_str());
      ensure(surface != nullptr, "read crosshair screenshot");
      ensure(surface->w == width && surface->h == next.resolutionHeight, "appearance screenshot uses selected resolution");
      auto whiteAt = [&](int offset) {
        Uint8 red = 0, green = 0, blue = 0, alpha = 0;
        ensure(SDL_ReadSurfacePixel(surface, width / 2 + offset * width / 1280, next.resolutionHeight / 2, &red, &green, &blue, &alpha),
               "read crosshair pixel");
        return red > 210 && green > 210 && blue > 210;
      };
      ensure(whiteAt(0), "all crosshair styles mark the camera ray center");
      ensure(whiteAt(4) == (style == Crosshair::SmallCross), "only the compact cross has a continuous short arm");
      ensure(whiteAt(10) == (style == Crosshair::Original), "only original has separated long arms");
      SDL_DestroySurface(surface);
    }
    screen_ = Screen::Settings;
    selection_ = 13;
    snapshot(number(shot++) + "-appearance-settings" + suffix);
    screen_ = Screen::Countdown;
    countdown_ = 3;
    snapshot(number(shot++) + "-text-countdown" + suffix);
    for (int i = 0; i < 12; ++i) session_.shoot(session_.targets()[0].position);
    session_.shoot({0, 0, -1});
    session_.tick(60);
    screen_ = Screen::Results;
    snapshot(number(shot++) + "-text-results" + suffix);
  }
  config_ = original;
  ensure(applyDisplay(config_), "restore display after appearance checks");
  saveSettings();
  session_.reset(Mode::Gridshot, config_);
  camera_ = {};
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_Log(
      "APPEARANCE PASS: crosshair keyboard/mouse/gamepad/persistence/defaults; "
      "three center/arm pixel masks; "
      "settings/countdown/results at 1080p and 1440p");
}
void App::verifyMouseSettings() {
  auto ensure = [](bool ok, const char *description) {
    if (!ok) throw std::runtime_error(std::string("Mouse settings check: ") + description);
  };
  auto key = [&](SDL_Keycode code, SDL_Keymod mod = SDL_KMOD_NONE, bool repeat = false) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = code;
    event.key.mod = mod;
    event.key.repeat = repeat;
    ensure(SDL_PushEvent(&event), "queue keyboard event");
    auto in = input();
    update(in, 0);
  };
  const Config original = config_;
  Config preview;
  preview.resolutionWidth = 1280;
  preview.resolutionHeight = 720;
  changeDisplay(preview);
  screen_ = Screen::Settings;
  selection_ = 0;
  key(SDLK_UP);
  ensure(selection_ == mouseSensitivitySetting, "up wraps from the first row to mouse sensitivity");
  key(SDLK_LEFT, SDL_KMOD_SHIFT, true);
  ensure(std::abs(config_.mouseCmPer360 - 39.99f) < 0.001f, "Shift plus repeated left makes a fine sensitivity adjustment");
  key(SDLK_RIGHT);
  key(SDLK_UP);
  ensure(selection_ == mouseCpiSetting && config_.mouseCmPer360 == 40, "coarse sensitivity adjustment snaps to the next centimeter");
  key(SDLK_UP);
  ensure(selection_ == 13, "navigation from the mouse section reaches the crosshair row");
  key(SDLK_DOWN);
  key(SDLK_RIGHT);
  key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  ensure(config_.mouseCpi == 451, "CPI supports coarse and single-count steps");
  mouse_ = {700, settingRowY(mouseSensitivitySetting) + 10};
  Input click{};
  click.click = true;
  update(click, 0);
  key(SDLK_RETURN);
  const auto saved = loadConfig(data_ / "settings.ini");
  ensure(selection_ == mouseSensitivitySetting && saved.mouseCpi == 451 && saved.mouseCmPer360 == 41,
         "mouse click targets the correct row and saves both values");
  screenshot_ = data_ / "39-mouse-settings-720p.bmp";
  for (int attempt = 0; attempt < 10 && !screenshot_.empty(); ++attempt) {
    draw();
    if (!screenshot_.empty()) SDL_Delay(10);
  }
  ensure(screenshot_.empty(), "capture 720p settings with the mouse section");

  config_.mouseCpi = 1000;
  config_.mouseCmPer360 = 25.4f;
  screen_ = Screen::Countdown;
  countdown_ = 3;
  rawStick_ = {};
  Input motion{};
  motion.deltaX = 1000;
  motion.deltaY = 100;
  for (double seconds : {0.01, 0.02}) {
    camera_ = {};
    update(motion, seconds);
    ensure(std::abs(camera_.yaw - radians(36)) < radians(0.001f) && std::abs(camera_.pitch + radians(3.6f)) < radians(0.001f),
           "the same mouse counts produce the same rotation at different frame times");
    ensure(std::abs(angularVelocity_.x - 36 / seconds) < 0.01, "HUD reports the measured mouse rotation per second");
  }
  screen_ = Screen::Settings;
  config_.horizontalSpeed = 360;
  config_.verticalSpeed = 240;
  key(SDLK_R);
  const auto reset = loadConfig(data_ / "settings.ini");
  ensure(reset.mouseCpi == 400 && reset.mouseCmPer360 == 40 && reset.horizontalSpeed == 300 && reset.verticalSpeed == 300,
         "restore defaults saves 400 CPI, 40 cm per turn, and 300 degrees per second on both stick axes");
  changeDisplay(original);
  renderer_->vsync(config_.vsync);
  session_.reset(Mode::Gridshot, config_);
  camera_ = {};
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_Log("MOUSE SETTINGS PASS: keyboard adjustment, click, persistence, defaults, frame-independent rotation, and 720p screenshot");
}
void App::verifyTracking() {
  auto ensure = [](bool ok, const char *description) {
    if (!ok) throw std::runtime_error(std::string("Tracking check: ") + description);
  };
  const Config original = config_;
  config_.duration = 15;
  rawStick_ = {};
  auto key = [&](SDL_Keycode code) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = code;
    ensure(SDL_PushEvent(&event), "queue key event");
    auto controls = input();
    rawStick_ = {};
    controls.deltaX = controls.deltaY = 0;
    update(controls, 0);
  };
  auto snapshot = [&](const char *filename) {
    screenshot_ = data_ / filename;
    if (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) {
      SDL_RestoreWindow(window_);
      SDL_SyncWindow(window_);
    }
    for (int i = 0; i < 10 && !screenshot_.empty(); ++i) {
      draw();
      if (!screenshot_.empty()) SDL_Delay(10);
    }
    ensure(screenshot_.empty(), "capture GPU-rendered tracking frame");
  };
  key(SDLK_DOWN);
  key(SDLK_RETURN);
  ensure(screen_ == Screen::Countdown && session_.mode() == Mode::GlideTrack, "keyboard selects Glide Track");
  Input neutral{};
  update(neutral, 3);
  update(neutral, 0.01);
  ensure(screen_ == Screen::Playing && session_.onTarget(), "tracking starts after countdown and detects overlap");
  snapshot("36-glide-track.bmp");
  key(SDLK_ESCAPE);
  const double pausedAt = session_.stats().elapsed;
  update(neutral, 3);
  ensure(screen_ == Screen::Paused && session_.stats().elapsed == pausedAt, "pause stops tracking clock");
  key(SDLK_ESCAPE);
  key(SDLK_R);
  ensure(screen_ == Screen::Countdown && session_.stats().tracking.secondsOnTarget == 0, "restart clears tracking score");

  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  mouse_ = {800, 410};
  Input click{};
  click.click = true;
  update(click, 0);
  ensure(screen_ == Screen::Countdown && session_.mode() == Mode::StrafeRecover, "mouse selects Strafe Recover");
  update(neutral, 3);
  update(neutral, 0.01);
  snapshot("37-strafe-recover.bmp");
  update(neutral, 15);
  ensure(screen_ == Screen::Results && session_.stats().tracking.turnSeconds > 0, "Strafe Recover displays completed results with turn data");
  const auto saved = loadRecords(historyPath_);
  ensure(!saved.empty() && saved.back().mode == Mode::StrafeRecover && saved.back().seconds == 15 && saved.back().tracking.secondsOnTarget > 0,
         "tracking results persist with fractional score");
  snapshot("38-tracking-results.bmp");
  config_ = original;
  session_.reset(Mode::Gridshot, config_);
  camera_ = {};
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_Log(
      "TRACKING PASS: keyboard/mouse/gamepad selection, trigger-free score, "
      "pause, restart, GPU HUD and results, local "
      "history");
}
void App::verifyHistory() {
  auto ensure = [](bool ok, const char *description) {
    if (!ok) throw std::runtime_error(std::string("History check: ") + description);
  };
  const auto fixture = data_ / ("history-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(fixture);
  const auto historyFile = fixture / "history.csv";
  const auto now = currentTimestamp();
  constexpr std::array hitsByRound = {4, 9, 6, 12, 17, 10, 16, 14, 20, 19, 14, 23, 17, 20, 24, 21, 25};
  for (size_t i = 0; i < hitsByRound.size(); ++i) {
    const int hits = hitsByRound[i];
    const auto completedAt = now - static_cast<std::int64_t>(hitsByRound.size() - i) * 10800;
    ensure(appendRecord(historyFile, {Mode::Gridshot, hits, hits + 2, 60, {}, completedAt}), "seed dated clicking history");
  }
  ensure(appendRecord(historyFile, {Mode::Sixshot, 4, 5, 15, {}, now}) && appendRecord(historyFile, {Mode::GlideTrack, 0, 0, 60, {32, 7, 0, 0}, now}) &&
             appendRecord(historyFile, {Mode::StrafeRecover, 0, 0, 60, {36.5, 8, 20, 11}, now}),
         "seed dated history from the other three drills");

  const auto originalHistoryPath = historyPath_;
  auto originalHistories = std::move(histories_);
  const Config original = config_;
  Config preview = config_;
  preview.resolutionWidth = 1280;
  preview.resolutionHeight = 720;
  preview.fullscreen = false;
  preview.duration = 60;
  changeDisplay(preview);
  historyPath_ = historyFile;
  loadHistory();
  session_.reset(Mode::Sixshot, config_);
  ensure(roundHistory().records.size() == 1 && roundHistory().records.front().hits == 4, "Sixshot excludes Gridshot and tracking rounds");
  session_.reset(Mode::GlideTrack, config_);
  ensure(roundHistory().records.size() == 1 && roundHistory().records.front().tracking.secondsOnTarget == 32, "Glide Track has its own history");
  session_.reset(Mode::StrafeRecover, config_);
  ensure(roundHistory().records.size() == 1 && roundHistory().records.front().tracking.turnRate() == 55, "Strafe Recover has its own history and turn scores");
  beginRound(Mode::Gridshot);
  session_.start();
  for (int i = 0; i < 26; ++i) ensure(session_.shoot(normalized(session_.targets().front().position)), "seed the current round's hits");
  session_.shoot({0, -1, 0});
  session_.shoot({0, -1, 0});
  session_.tick(60);
  finish();
  ensure(historyPage_ == 0 && historyPageCount() == 3 && roundHistory().records.size() == 18 && roundHistory().leaderboard.front() == 17 &&
             roundHistory().timeline.front() == 0 && roundHistory().timeline.back() == 17,
         "the new round opens the top ranks and extends the dated history");
  const auto completedAt = roundHistory().records.back().completedAt;
  ensure(completedAt >= now && formatTimestamp(completedAt).size() == 19, "the finished round has a complete local date and time");
  loadHistory();
  ensure(roundHistory().records.size() == 18 && roundHistory().records.back().completedAt == completedAt && roundHistory().records.back().seconds == 60,
         "all Gridshot rounds and the completion timestamp remain after reloading the CSV");

  screenshot_ = data_ / "40-gridshot-history-720p.bmp";
  for (int attempt = 0; attempt < 10 && !screenshot_.empty(); ++attempt) {
    draw();
    if (!screenshot_.empty()) SDL_Delay(10);
  }
  ensure(screenshot_.empty(), "capture the paginated results on the GPU");
  Input controls{};
  controls.right = true;
  update(controls, 0);
  ensure(historyPage_ == 1 && selection_ == 0, "right pages through history and preserves the selected action");
  controls = {};
  controls.click = true;
  mouse_ = {nextPageX + 10, pagerTop + 10};
  update(controls, 0);
  update(controls, 0);
  ensure(historyPage_ == 2, "mouse Next reaches the last ranked page and stops at the boundary");
  SDL_Event wheel{};
  wheel.type = SDL_EVENT_MOUSE_WHEEL;
  wheel.wheel.y = 1;
  ensure(SDL_PushEvent(&wheel), "queue a wheel event");
  auto scrolled = input();
  update(scrolled, 0);
  ensure(historyPage_ == 1, "scrolling up goes to the previous ranked page");
  controls = {};
  controls.down = true;
  update(controls, 0);
  ensure(selection_ == 1 && historyPage_ == 1, "vertical navigation still selects the main menu action");
  controls.confirm = true;
  controls.down = false;
  update(controls, 0);
  ensure(screen_ == Screen::Home, "confirm returns to the main menu");

  historyPath_ = fixture;
  finish();
  ensure(!notice_.empty() && historyPage_ == 0 && roundHistory().records.size() == 19 && loadRecords(historyFile).size() == 21,
         "an unwritable history reports failure while keeping the result visible for this session");
  historyPath_ = originalHistoryPath;
  histories_ = std::move(originalHistories);
  notice_.clear();
  changeDisplay(original);
  session_.reset(Mode::Gridshot, config_);
  camera_ = {};
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_Log("HISTORY PASS: dated CSV reload, independent ranked drills, time order, paging, save failure, and GPU results screenshot");
}
void App::verifySnake() {
  const auto ensure = [](bool ok, const char *description) {
    if (!ok) throw std::runtime_error(std::string("Snake check: ") + description);
  };
  const Config original = config_;
  Config test = config_;
  test.fullscreen = false;
  test.resolutionWidth = 1280;
  test.resolutionHeight = 720;
  test.fov = Config{}.fov;
  test.targetScale = Config{}.targetScale;
  test.duration = 15;
  changeDisplay(test);
  ensure(renderer_->renderWidth() == 1280 && renderer_->renderHeight() == 720, "use a 720p window for Snake evidence");

  const auto fixture = data_ / ("snake-history-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(fixture);
  const auto originalHistoryPath = historyPath_;
  auto originalHistories = std::move(histories_);
  auto originalSession = std::move(session_);
  session_ = Session(654);
  historyPath_ = fixture / "history.csv";
  ensure(appendRecord(historyPath_, {Mode::Gridshot, 22, 32, 15, {}, currentTimestamp() - 60}), "set up a separate Gridshot history record");
  {
    std::ofstream legacy(historyPath_, std::ios::app);
    legacy << "SNAKE,3,5,15," << currentTimestamp() - 30 << '\n';
    ensure(static_cast<bool>(legacy), "set up an earlier Snake score with the legacy CSV ID");
  }
  ensure(appendRecord(historyPath_, {Mode::LargeSnake, 4, 6, 15, {}, currentTimestamp() - 20}), "set up a separate earlier Large Snake score");
  loadHistory();

  const auto process = [&](SDL_Event event) {
    ensure(SDL_PushEvent(&event), "queue SDL event");
    auto controls = input();
    rawStick_ = {};
    if (event.type != SDL_EVENT_MOUSE_MOTION) controls.deltaX = controls.deltaY = 0;
    update(controls, 0);
  };
  const auto key = [&](SDL_Keycode code) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = code;
    process(event);
  };
  const auto click = [&](float x = 0, float y = 0) {
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = x;
    event.button.y = y;
    process(event);
  };
  int windowWidth = 0, windowHeight = 0;
  ensure(SDL_GetWindowSize(window_, &windowWidth, &windowHeight), "read window coordinates for mouse navigation");
  const auto clickCard = [&](int index) {
    const auto card = modeCard(index);
    click((card.x + card.width / 2) * windowWidth / 1280, (card.y + cardHeight / 2) * windowHeight / 720);
  };
  const auto cancelCountdown = [&] {
    key(SDLK_ESCAPE);
    key(SDLK_UP);
    key(SDLK_RETURN);
    ensure(screen_ == Screen::Home, "cancel a countdown through the pause menu");
  };
  const auto snapshot = [&](const char *filename) {
    screenshot_ = data_ / filename;
    if (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) {
      SDL_RestoreWindow(window_);
      SDL_SyncWindow(window_);
    }
    for (int attempt = 0; attempt < 10 && !screenshot_.empty(); ++attempt) {
      draw();
      if (!screenshot_.empty()) SDL_Delay(10);
    }
    ensure(screenshot_.empty(), "capture GPU-rendered Snake frame");
  };
  const auto body = [&] {
    const auto &targets = session_.targets();
    ensure(targets.size() == snakeLength, "show the full eight-cell Snake body");
    std::array<int, snakeLength> cells{};
    std::transform(targets.begin(), targets.end(), cells.begin(), [](const Target &target) { return target.cell; });
    return cells;
  };
  const auto aimAt = [&](Vec3 aim) {
    const float radiansPerCount = radians(config_.mouseDegreesPerCount());
    SDL_FlushEvent(SDL_EVENT_MOUSE_MOTION);
    SDL_Event motion{};
    motion.type = SDL_EVENT_MOUSE_MOTION;
    motion.motion.xrel = std::round((std::atan2(aim.x, aim.z) - camera_.yaw) / radiansPerCount);
    motion.motion.yrel = std::round((std::atan2(aim.y, std::hypot(aim.x, aim.z)) - camera_.pitch) / radiansPerCount) * (config_.invertY ? 1 : -1);
    process(motion);
  };

  for (int index = 0; index < homeSmallSnake; ++index) {
    clickCard(index);
    ensure(screen_ == Screen::Countdown && session_.mode() == homeModes[index], "the original four drill cards still open their rounds");
    cancelCountdown();
  }

  struct SnakeCheck {
    int card;
    const char *defaultView;
    const char *afterHit;
    const char *results;
    const char *zeroResults;
  };
  constexpr std::array checks{
      SnakeCheck{homeSmallSnake, "43-small-snake-default-720p.bmp", "44-small-snake-after-hit-720p.bmp", "45-small-snake-results-720p.bmp",
                 "46-small-snake-zero-hit-720p.bmp"},
      SnakeCheck{homeLargeSnake, "47-large-snake-default-720p.bmp", "48-large-snake-after-hit-720p.bmp", "49-large-snake-results-720p.bmp",
                 "50-large-snake-zero-hit-720p.bmp"},
  };
  Input neutral{};
  for (const auto &check : checks) {
    const auto mode = homeModes[check.card];
    if (mode == Mode::LargeSnake) key(SDLK_RIGHT);
    key(SDLK_DOWN);
    ensure(selection_ == (mode == Mode::SmallSnake ? 2 : 3), "navigation keeps its column across the paired drills");
    key(SDLK_DOWN);
    ensure(selection_ == check.card, "navigation keeps its column into the Snake row");
    key(SDLK_LEFT);
    ensure(selection_ != check.card && isSnake(homeModes[selection_]), "left switches to the other Snake card");
    key(SDLK_RIGHT);
    ensure(selection_ == check.card, "right switches back to the initial Snake card");
    if (mode == Mode::LargeSnake) snapshot("42-snake-home-720p.bmp");
    key(SDLK_RETURN);
    ensure(screen_ == Screen::Countdown && session_.mode() == mode, "keyboard selects each Snake card");
    click();
    ensure(session_.stats().shots == 0, "Snake countdown blocks mouse shots");
    cancelCountdown();

    session_ = Session(654);
    clickCard(check.card);
    ensure(screen_ == Screen::Countdown && session_.mode() == mode, "mouse selects each rendered Snake card");
    update(neutral, 3);
    ensure(screen_ == Screen::Playing, "Snake starts when countdown ends");
    const auto before = body();
    update(neutral, 0.5);
    ensure(body() == before && session_.stats().shots == 0, "waiting does not move the snake");
    snapshot(check.defaultView);
    aimAt(session_.targets()[0].position);
    click();
    const auto after = body();
    ensure(session_.stats().shots == 1 && session_.stats().hits == 1 && std::equal(before.begin() + 1, before.end(), after.begin()),
           "mouse hit increments one score and advances the eight-cell body once");
    camera_ = {};
    snapshot(check.afterHit);
    aimAt(session_.targets()[3].position);
    click();
    ensure(session_.stats().shots == 2 && session_.stats().hits == 1 && body() == after, "mouse shot at a body sphere records a miss without moving");
    key(SDLK_ESCAPE);
    update(neutral, 5);
    click();
    ensure(screen_ == Screen::Paused && session_.stats().elapsed == 0.5 && session_.stats().shots == 2 && body() == after,
           "pause holds the Snake clock and body");
    key(SDLK_ESCAPE);
    update(neutral, 15);
    ensure(
        screen_ == Screen::Results && session_.stats().accuracy() == 50 && formatMillisecondsPerHit(session_.stats().elapsed, session_.stats().hits) == "15000",
        "Snake results compute accuracy and ms/hit from the completed round");
    loadHistory();
    const auto &history = roundHistory();
    ensure(history.records.size() == 2 && history.leaderboard.front() == 0 && history.records.front().hits == (mode == Mode::SmallSnake ? 3 : 4),
           "the earlier score stays on its own Snake leaderboard and ranks above the new one");
    const auto &saved = history.records.back();
    ensure(saved.mode == mode && saved.hits == 1 && saved.shots == 2 && saved.seconds == 15, "the result reloads on its own leaderboard with its score intact");
    snapshot(check.results);
    key(SDLK_R);
    ensure(screen_ == Screen::Countdown && session_.mode() == mode && session_.stats().shots == 0 && session_.stats().hits == 0,
           "restart starts a new round of the same mode and clears the score");
    update(neutral, 3);
    const auto restarted = body();
    aimAt((session_.targets()[0].position + session_.targets()[1].position) * 0.5f);
    click();
    ensure(session_.stats().shots == 1 && session_.stats().hits == 0 && body() == restarted,
           "shooting a connector takes one shot and leaves the snake in place");
    update(neutral, 15);
    ensure(screen_ == Screen::Results && formatMillisecondsPerHit(session_.stats().elapsed, 0) == "--" && roundHistory().records.size() == 3,
           "zero-hit Snake has no ms/hit and is also recorded");
    snapshot(check.zeroResults);
    key(SDLK_ESCAPE);
    ensure(screen_ == Screen::Home, "return to the menu from either Snake result screen");
  }

  test.fov = 60;
  test.targetScale = 1.5f;
  changeDisplay(test);
  session_ = Session(654);
  clickCard(homeLargeSnake);
  update(neutral, 3);
  ensure(screen_ == Screen::Playing && session_.mode() == Mode::LargeSnake && config_.fov == 60 && config_.targetScale == 1.5f,
         "start Large Snake from the menu at 60 degree FOV and 150 percent target size");
  const auto fitsView = [&](const Target &target, const Camera &camera) {
    const float horizontalSlope = std::tan(radians(config_.fov) / 2);
    const float verticalSlope = horizontalSlope * renderer_->renderHeight() / renderer_->renderWidth();
    const float depth = dot(target.position, camera.forward());
    const float x = std::abs(dot(target.position, camera.right()));
    const float y = std::abs(dot(target.position, camera.up()));
    return (depth * horizontalSlope - x) / std::hypot(1.0f, horizontalSlope) > target.radius &&
           (depth * verticalSlope - y) / std::hypot(1.0f, verticalSlope) > target.radius;
  };
  for (int i = 0; i < snakeStepsPerSecond * test.duration && fitsView(session_.targets().front(), {}); ++i) {
    aimAt(session_.targets().front().position);
    click();
  }
  const auto edge = session_.targets().front();
  ensure(!fitsView(edge, {}), "the seeded Large Snake route reaches an edge tail clipped by the starting view");
  camera_ = {};
  snapshot("51-large-snake-edge-start-60deg-150pct-720p.bmp");
  aimAt(edge.position);
  ensure(fitsView(edge, camera_) && rayHitsSphere({}, camera_.forward(), edge.position, edge.radius),
         "ordinary mouse motion brings the entire edge sphere into view and under the crosshair");
  snapshot("52-large-snake-edge-turned-60deg-150pct-720p.bmp");
  const int hits = session_.stats().hits;
  click();
  ensure(session_.stats().hits == hits + 1 && session_.targets().front().cell != edge.cell, "the mouse shot hits the edge tail and advances the route");
  SDL_Log("LARGE SNAKE EDGE PASS: 60 degree FOV, 150 percent size; edge cell=%d; full sphere visible after SDL mouse rotation and hit", edge.cell);

  historyPath_ = originalHistoryPath;
  histories_ = std::move(originalHistories);
  session_ = std::move(originalSession);
  changeDisplay(original);
  camera_ = {};
  screen_ = Screen::Home;
  selection_ = 0;
  setCapture();
  SDL_Log(
      "SNAKE PASS: both cards via keyboard and mouse; four original cards via mouse; countdown, tail hits, misses, pause, restart, 720p frames and ranked CSV");
}
void App::smokeStep() {
  if (frame_ == 3) screenshot_ = data_ / "01-home.bmp";
  if (frame_ == 5) {
    screen_ = Screen::Settings;
    selection_ = 2;
    screenshot_ = data_ / "02-settings.bmp";
  }
  if (frame_ == 7) {
    beginRound(Mode::Gridshot);
    screenshot_ = data_ / "03-countdown.bmp";
  }
  if (frame_ == 9) {
    session_.start();
    screen_ = Screen::Playing;
    countdown_ = 0;
    screenshot_ = data_ / "04-gridshot.bmp";
  }
  if (frame_ == 11) {
    pause("Smoke check: pause excludes elapsed time");
    screenshot_ = data_ / "05-paused.bmp";
  }
  if (frame_ == 13) {
    beginRound(Mode::Sixshot);
    session_.start();
    screen_ = Screen::Playing;
    screenshot_ = data_ / "06-sixshot.bmp";
  }
  if (frame_ == 15) {
    for (int i = 0; i < 12; ++i) session_.shoot(session_.targets()[0].position);
    session_.shoot({0, 0, -1});
    session_.tick(config_.duration);
    finish();
    smokeShots_ = session_.stats().shots;
    screenshot_ = data_ / "07-results.bmp";
  }
  if (frame_ == 17) {
    screen_ = Screen::Home;
    setCapture();
    SDL_SetWindowSize(window_, 1000, 700);
  }
  if (frame_ == 20) screenshot_ = data_ / "08-resized.bmp";
  if (frame_ == 23) {
    screen_ = Screen::Settings;
    selection_ = 4;
    config_.curve = ResponseCurve::ReverseS;
    config_.curveStrength = 0.75f;
    rawStick_ = {0.55f, 0};
    screenshot_ = data_ / "15-resized-settings.bmp";
  }
  if (frame_ == 25) {
    screen_ = Screen::ConfirmQuit;
    selection_ = 0;
    quitSelected_ = false;
    screenshot_ = data_ / "41-quit-confirmation.bmp";
  }
  if (frame_ == 26) running_ = false;
}
int App::run() {
  if (profile_) return profile();
  Uint64 last = SDL_GetPerformanceCounter();
  while (running_) {
    // Apply GPU/presentation backpressure before polling fresh device state.
    renderer_->waitForFrame();
    auto in = input();
    const Uint64 now = SDL_GetPerformanceCounter();
    const double seconds = static_cast<double>(now - last) / SDL_GetPerformanceFrequency();
    last = now;
    if (smoke_) {
      smokeStep();
      in = {};
    } else
      update(in, seconds);
    if (!running_) break;
    draw();
    ++frame_;
    if (!focused_ || (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED)) SDL_Delay(15);
  }
  if (smoke_) {
    SDL_Log("SMOKE %s: frames=%d; shots=%d; hits=%d; GPU_errors=%d", validationErrors == 0 && smokeShots_ == 13 ? "PASS" : "FAIL", frame_, smokeShots_,
            session_.stats().hits, validationErrors);
    return validationErrors == 0 && smokeShots_ == 13 ? 0 : 1;
  }
  saveSettings();
  return 0;
}
int App::profile() {
  const Config original = config_;
  std::ofstream csv(data_ / "frame-profile.csv");
  if (!csv) throw std::runtime_error("Cannot create frame profile");
  csv << "vsync_requested,present_mode,frames_in_flight,wait_before_input,"
         "frame,frame_ms,pre_input_wait_ms,input_ms,"
         "input_to_submit_ms,acquire_after_input_ms,encode_ms,submit_ms\n";
  const auto display = SDL_GetDisplayForWindow(window_);
  const auto *mode = SDL_GetCurrentDisplayMode(display);
  SDL_Log(
      "PROFILE ENV: SDL=%d; render=%ux%u; fullscreen=%d; displayHz=%.3f; "
      "warmup=60; samples=240; Sixshot fixed seed; "
      "CPU timings only",
      SDL_GetVersion(), renderer_->renderWidth(), renderer_->renderHeight(), config_.fullscreen, mode ? mode->refresh_rate : 0);
  auto elapsed = [](Uint64 a, Uint64 b) { return 1000.0 * (b - a) / SDL_GetPerformanceFrequency(); };
  auto percentile = [](std::vector<double> values, double q) {
    std::sort(values.begin(), values.end());
    return values[static_cast<size_t>((values.size() - 1) * q)];
  };
  struct Schedule {
    Uint32 depth;
    bool early;
  };
  for (bool vsync : {true, false})
    for (const auto schedule : {Schedule{2, false}, Schedule{1, false}, Schedule{1, true}}) {
      renderer_->framesInFlight(schedule.depth);
      renderer_->vsync(vsync);
      session_ = Session(1234);
      config_.duration = 300;
      session_.reset(Mode::Sixshot, config_);
      session_.start();
      camera_ = {};
      std::vector<double> frames, ages, acquires, encodes;
      Uint64 last = SDL_GetPerformanceCounter();
      for (int frame = 0; frame < 300 && running_; ++frame) {
        const auto start = SDL_GetPerformanceCounter();
        if (schedule.early) renderer_->waitForFrame();
        const auto polling = SDL_GetPerformanceCounter();
        input();
        const auto sampled = SDL_GetPerformanceCounter();
        if (!running_) break;
        // Fixed scene and neutral input make schedule comparisons reproducible.
        screen_ = Screen::Playing;
        rawStick_ = {};
        Input neutral{};
        update(neutral, static_cast<double>(sampled - last) / SDL_GetPerformanceFrequency());
        last = sampled;
        draw();
        const auto end = SDL_GetPerformanceCounter();
        const auto &metrics = renderer_->frameMetrics();
        if (metrics.submittedAt == 0) {
          SDL_RestoreWindow(window_);
          SDL_SyncWindow(window_);
          continue;
        }
        if (frame < 60) continue;
        const double frameMs = elapsed(start, end), ageMs = elapsed(sampled, metrics.submittedAt);
        frames.push_back(frameMs);
        ages.push_back(ageMs);
        acquires.push_back(metrics.acquireMs);
        encodes.push_back(metrics.encodeMs);
        csv << vsync << ',' << renderer_->presentModeName() << ',' << schedule.depth << ',' << schedule.early << ',' << frame - 60 << ',' << frameMs << ','
            << elapsed(start, polling) << ',' << elapsed(polling, sampled) << ',' << ageMs << ',' << metrics.acquireMs << ',' << metrics.encodeMs << ','
            << metrics.submitMs << '\n';
      }
      if (frames.empty() || !running_) return 1;
      SDL_Log(
          "PROFILE: vsync=%d; actual=%s; depth=%u; waitBeforeInput=%d; n=%zu; "
          "frame_p50=%.3fms; frame_p95=%.3fms; "
          "inputToSubmit_p50=%.3fms; inputToSubmit_p95=%.3fms; "
          "acquire_p50=%.3fms; encode_p50=%.3fms",
          vsync, renderer_->presentModeName(), schedule.depth, schedule.early, frames.size(), percentile(frames, 0.5), percentile(frames, 0.95),
          percentile(ages, 0.5), percentile(ages, 0.95), percentile(acquires, 0.5), percentile(encodes, 0.5));
    }
  config_ = original;
  renderer_->framesInFlight(1);
  renderer_->vsync(config_.vsync);
  SDL_Log(
      "PROFILE COMPLETE: CPU input-to-submit is not physical input-to-photon "
      "latency; raw samples in "
      "frame-profile.csv");
  return 0;
}
}  // namespace
}  // namespace joy

int main(int argc, char **argv) {
  bool smoke = false, profile = false;
  std::filesystem::path data;
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--smoke") == 0)
      smoke = true;
    else if (std::strcmp(argv[i], "--profile") == 0)
      profile = true;
    else if (std::strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc)
      data = joy::utf8Path(argv[++i]);
  }
  try {
    if (smoke && profile) throw std::runtime_error("Use either --smoke or --profile");
    if (profile && data.empty()) throw std::runtime_error("--profile requires --data-dir to keep diagnostic data separate");
    if (data.empty()) {
      char *path = SDL_GetPrefPath("", joy::appName);
      if (!path) throw std::runtime_error(SDL_GetError());
      data = joy::utf8Path(path);
      SDL_free(path);
      if (smoke) data /= "smoke";
    }
    std::filesystem::create_directories(data);
    joy::logFile.open(data / "joystick.log", std::ios::trunc);
    SDL_SetLogOutputFunction(joy::logOutput, nullptr);
    SDL_SetHintWithPriority(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, "0", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_MOUSE_RELATIVE_SPEED_SCALE, "1", SDL_HINT_OVERRIDE);
    if (smoke || profile) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) throw std::runtime_error(SDL_GetError());
    int result;
    {
      joy::App app(data, smoke, profile);
      app.init();
      result = app.run();
    }
    SDL_Quit();
    return smoke && joy::validationErrors > 0 ? 1 : result;
  } catch (const std::exception &e) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Fatal: %s", e.what());
    if (!smoke) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, joy::appName, e.what(), nullptr);
    SDL_Quit();
    return 1;
  }
}
