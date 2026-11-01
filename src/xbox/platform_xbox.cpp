// Released under the MIT License. See LICENSE for details.

#include "platform_xbox.h"
#include "xbox_console_renderer.h"

#include <windows.h>
#include <winsock2.h>
#include <direct.h>
#include <sys/stat.h>
#include <mutex>
#include <vector>
#include <winrt/Windows.Storage.h>

#if BA_ENABLE_OS_FONT_RENDERING
#include <d2d1_1.h>
#include <d2d1_1helper.h>
#include <d3d11.h>
#include <dwrite.h>
#include <dxgi.h>
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dxgi.lib")
#endif

#include "ballistica/shared/ballistica.h"
#include "ballistica/shared/foundation/exception.h"
#include "ballistica/shared/math/rect.h"
#include "xbox_logger.h"

namespace ballistica::core {

PlatformXbox::PlatformXbox() = default;

auto PlatformXbox::UTF8Encode(std::wstring_view str) -> std::string {
  if (str.empty()) return {};
  int size_needed = WideCharToMultiByte(
      CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0, nullptr, nullptr);
  std::string result(size_needed, 0);
  WideCharToMultiByte(
      CP_UTF8, 0, str.data(), static_cast<int>(str.size()), &result[0], size_needed, nullptr, nullptr);
  return result;
}

auto PlatformXbox::UTF8Decode(std::string_view str) -> std::wstring {
  if (str.empty()) return {};
  int size_needed = MultiByteToWideChar(
      CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
  std::wstring result(size_needed, 0);
  MultiByteToWideChar(
      CP_UTF8, 0, str.data(), static_cast<int>(str.size()), &result[0], size_needed);
  return result;
}

auto PlatformXbox::GetNativeStackTrace() -> NativeStackTrace* {
  return nullptr;
}

auto PlatformXbox::GetDeviceUUIDInputs() -> std::list<std::string> {
  return { "xbox_uwp_device" };
}

auto PlatformXbox::DoGetConfigDirectoryMonolithicDefault() -> std::optional<std::string> {
  try {
    auto localPath = winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path();
    std::string configdir = UTF8Encode(localPath.c_str()) + "\\BallisticaKit";
    return configdir;
  } catch (...) {
    return "BallisticaKit";
  }
}

auto PlatformXbox::DoGetDataDirectoryMonolithicDefault() -> std::string {
  return ".";
}

auto PlatformXbox::Remove(const char* path) -> int {
  return _wremove(UTF8Decode(path).c_str());
}

auto PlatformXbox::Stat(const char* path, struct BA_STAT* buffer) -> int {
  return _wstat(UTF8Decode(path).c_str(), buffer);
}

auto PlatformXbox::Rename(const char* oldname, const char* newname) -> int {
  return _wrename(UTF8Decode(oldname).c_str(), UTF8Decode(newname).c_str());
}

auto PlatformXbox::DoAbsPath(const std::string& path, std::string* outpath) -> bool {
  wchar_t buffer[MAX_PATH];
  if (_wfullpath(buffer, UTF8Decode(path).c_str(), MAX_PATH) != nullptr) {
    *outpath = UTF8Encode(buffer);
    return true;
  }
  return false;
}

auto PlatformXbox::FOpen(const char* path, const char* mode) -> FILE* {
  return _wfopen(UTF8Decode(path).c_str(), UTF8Decode(mode).c_str());
}

auto PlatformXbox::GetErrnoString() -> std::string {
  char buf[256];
  strerror_s(buf, sizeof(buf), errno);
  return std::string(buf);
}

auto PlatformXbox::GetSocketErrorString() -> std::string {
  return "WSA error " + std::to_string(WSAGetLastError());
}

auto PlatformXbox::GetSocketError() -> int {
  return WSAGetLastError();
}

void PlatformXbox::DoMakeDir(const std::string& dir, bool quiet) {
  int result = _wmkdir(UTF8Decode(dir).c_str());
  if (result != 0 && !quiet) {
    if (errno != EEXIST) {
      throw Exception("Unable to create dir '" + dir + "': " + GetErrnoString());
    }
  }
}

auto PlatformXbox::GetLocaleTag() -> std::string {
  return "en-US";
}

auto PlatformXbox::DoGetDeviceName() -> std::string {
  return "Xbox Series";
}

auto PlatformXbox::DoGetDeviceDescription() -> std::string {
  return "Xbox Series Console";
}

auto PlatformXbox::DoHasTouchScreen() -> bool {
  return false;
}

void PlatformXbox::EmitPlatformLog(std::string_view name, LogLevel level, std::string_view msg) {
  std::string formatted = "[" + std::string(name) + "] " + std::string(msg);
  BootLog("%s", formatted.c_str());
}

void PlatformXbox::SetEnv(const std::string& name, const std::string& value) {
  _putenv_s(name.c_str(), value.c_str());
}

auto PlatformXbox::GetEnv(const std::string& name) -> std::optional<std::string> {
  char* val = nullptr;
  size_t len = 0;
  if (_dupenv_s(&val, &len, name.c_str()) == 0 && val != nullptr) {
    std::string result(val);
    free(val);
    return result;
  }
  return std::nullopt;
}

auto PlatformXbox::GetIsStdinATerminal() -> bool {
  return false;
}

auto PlatformXbox::GetOSVersionString() -> std::string {
  return "Xbox OS (Windows 10 UWP)";
}

auto PlatformXbox::GetCWD() -> std::string {
  wchar_t buffer[MAX_PATH];
  if (GetCurrentDirectoryW(MAX_PATH, buffer)) {
    return UTF8Encode(buffer);
  }
  return ".";
}

void PlatformXbox::Unlink(const char* path) {
  _wunlink(UTF8Decode(path).c_str());
}

void PlatformXbox::CloseSocket(int socket) {
  closesocket(socket);
}

auto PlatformXbox::GetBroadcastAddrs() -> std::vector<uint32_t> {
  return { 0xFFFFFFFF };
}

auto PlatformXbox::SetSocketNonBlocking(int sd) -> bool {
  u_long iMode = 1;
  return (ioctlsocket(sd, FIONBIO, &iMode) == 0);
}

auto PlatformXbox::GetLegacyPlatformName() -> std::string {
  return "windows";
}

auto PlatformXbox::GetLegacySubplatformName() -> std::string {
  return "xbox";
}

#if BA_ENABLE_OS_FONT_RENDERING

static ID2D1Factory1* g_d2d_factory = nullptr;
static IDWriteFactory* g_dwrite_factory = nullptr;
static ID3D11Device* g_d3d11_device = nullptr;
static ID3D11DeviceContext* g_d3d11_context = nullptr;
static ID2D1Device* g_d2d_device = nullptr;
static std::once_flag g_font_factories_init_flag;

static constexpr float kBaseFontSize = 26.0f;
static constexpr wchar_t kFontFamily[] = L"Segoe UI";
static constexpr DWRITE_FONT_WEIGHT kFontWeight = DWRITE_FONT_WEIGHT_SEMI_BOLD;

static void InitFontFactories_() {
  HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED,
                                 IID_PPV_ARGS(&g_d2d_factory));
  if (FAILED(hr)) return;

  hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                           reinterpret_cast<IUnknown**>(&g_dwrite_factory));
  if (FAILED(hr)) return;

  D3D_FEATURE_LEVEL feature_level = D3D_FEATURE_LEVEL_11_0;
  hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                         D3D11_CREATE_DEVICE_BGRA_SUPPORT, &feature_level, 1,
                         D3D11_SDK_VERSION, &g_d3d11_device, nullptr,
                         &g_d3d11_context);
  if (FAILED(hr)) return;

  IDXGIDevice* dxgi_device = nullptr;
  hr = g_d3d11_device->QueryInterface(IID_PPV_ARGS(&dxgi_device));
  if (FAILED(hr)) return;

  hr = g_d2d_factory->CreateDevice(dxgi_device, &g_d2d_device);
  dxgi_device->Release();
}

struct WinTextTextureData_ {
  std::vector<uint8_t> pixels;
  int width{};
  int height{};
};

auto PlatformXbox::CreateTextTexture(int width, int height,
                                     const std::vector<std::string>& strings,
                                     const std::vector<float>& positions,
                                     const std::vector<float>& widths,
                                     float scale) -> void* {
  std::call_once(g_font_factories_init_flag, InitFontFactories_);
  if (!g_d2d_device || !g_dwrite_factory || !g_d3d11_device) {
    return nullptr;
  }

  D3D11_TEXTURE2D_DESC rt_desc{};
  rt_desc.Width = static_cast<UINT>(width);
  rt_desc.Height = static_cast<UINT>(height);
  rt_desc.MipLevels = 1;
  rt_desc.ArraySize = 1;
  rt_desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  rt_desc.SampleDesc.Count = 1;
  rt_desc.Usage = D3D11_USAGE_DEFAULT;
  rt_desc.BindFlags = D3D11_BIND_RENDER_TARGET;

  ID3D11Texture2D* rt_texture = nullptr;
  HRESULT hr = g_d3d11_device->CreateTexture2D(&rt_desc, nullptr, &rt_texture);
  if (FAILED(hr)) return nullptr;

  D3D11_TEXTURE2D_DESC staging_desc = rt_desc;
  staging_desc.Usage = D3D11_USAGE_STAGING;
  staging_desc.BindFlags = 0;
  staging_desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

  ID3D11Texture2D* staging_texture = nullptr;
  hr = g_d3d11_device->CreateTexture2D(&staging_desc, nullptr, &staging_texture);
  if (FAILED(hr)) {
    rt_texture->Release();
    return nullptr;
  }

  IDXGISurface* dxgi_surface = nullptr;
  hr = rt_texture->QueryInterface(IID_PPV_ARGS(&dxgi_surface));
  if (FAILED(hr)) {
    staging_texture->Release();
    rt_texture->Release();
    return nullptr;
  }

  ID2D1DeviceContext* dc = nullptr;
  hr = g_d2d_device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc);
  if (FAILED(hr)) {
    dxgi_surface->Release();
    staging_texture->Release();
    rt_texture->Release();
    return nullptr;
  }

  ID2D1Bitmap1* target_bitmap = nullptr;
  D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
  hr = dc->CreateBitmapFromDxgiSurface(dxgi_surface, &bp, &target_bitmap);
  dxgi_surface->Release();
  if (FAILED(hr)) {
    dc->Release();
    staging_texture->Release();
    rt_texture->Release();
    return nullptr;
  }
  dc->SetTarget(target_bitmap);
  target_bitmap->Release();

  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

  ID2D1SolidColorBrush* white_brush = nullptr;
  hr = dc->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &white_brush);
  if (FAILED(hr) || !white_brush) {
    dc->EndDraw();
    dc->SetTarget(nullptr);
    dc->Release();
    staging_texture->Release();
    rt_texture->Release();
    return nullptr;
  }

  IDWriteTextFormat* text_format = nullptr;
  hr = g_dwrite_factory->CreateTextFormat(
      kFontFamily, nullptr, kFontWeight, DWRITE_FONT_STYLE_NORMAL,
      DWRITE_FONT_STRETCH_NORMAL, kBaseFontSize * scale, L"", &text_format);
  if (FAILED(hr) || !text_format) {
    white_brush->Release();
    dc->EndDraw();
    dc->SetTarget(nullptr);
    dc->Release();
    staging_texture->Release();
    rt_texture->Release();
    return nullptr;
  }

  for (size_t i = 0; i < strings.size(); ++i) {
    std::wstring wtext = UTF8Decode(strings[i]);
    IDWriteTextLayout* layout = nullptr;
    hr = g_dwrite_factory->CreateTextLayout(
        wtext.c_str(), static_cast<UINT32>(wtext.size()), text_format,
        100000.0f, 100000.0f, &layout);
    if (FAILED(hr) || !layout) continue;

    DWRITE_LINE_METRICS line_metrics{};
    UINT32 line_count = 0;
    layout->GetLineMetrics(&line_metrics, 1, &line_count);
    float baseline = (line_count > 0) ? line_metrics.baseline : 0.0f;

    float draw_x = positions[i * 2];
    float draw_y = positions[i * 2 + 1] - baseline;
    D2D1_POINT_2F origin = D2D1::Point2F(draw_x, draw_y);

    dc->DrawTextLayout(origin, layout, white_brush,
                       D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    layout->Release();
  }

  text_format->Release();
  white_brush->Release();

  dc->EndDraw();
  dc->SetTarget(nullptr);
  dc->Release();

  g_d3d11_context->CopyResource(staging_texture, rt_texture);
  rt_texture->Release();

  auto* result = new WinTextTextureData_();
  result->width = width;
  result->height = height;
  result->pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

  D3D11_MAPPED_SUBRESOURCE mapped{};
  hr = g_d3d11_context->Map(staging_texture, 0, D3D11_MAP_READ, 0, &mapped);
  if (SUCCEEDED(hr)) {
    const auto* src = static_cast<const uint8_t*>(mapped.pData);
    uint8_t* dst = result->pixels.data();
    const size_t row_bytes = static_cast<size_t>(width) * 4;
    for (int row = 0; row < height; ++row) {
      memcpy(dst + row * row_bytes, src + row * mapped.RowPitch, row_bytes);
    }
    g_d3d11_context->Unmap(staging_texture, 0);
  }
  staging_texture->Release();

  const size_t pixel_count = static_cast<size_t>(width) * static_cast<size_t>(height);
  for (size_t p = 0; p < pixel_count; ++p) {
    std::swap(result->pixels[p * 4 + 0], result->pixels[p * 4 + 2]);
  }

  return result;
}

auto PlatformXbox::GetTextTextureData(void* tex) -> uint8_t* {
  return static_cast<WinTextTextureData_*>(tex)->pixels.data();
}

void PlatformXbox::FreeTextTexture(void* tex) {
  delete static_cast<WinTextTextureData_*>(tex);
}

void PlatformXbox::GetTextBoundsAndWidth(const std::string& text, Rect* r, float* width) {
  std::call_once(g_font_factories_init_flag, InitFontFactories_);
  if (!g_dwrite_factory) return;

  std::wstring wtext = UTF8Decode(text);
  IDWriteTextFormat* text_format = nullptr;
  HRESULT hr = g_dwrite_factory->CreateTextFormat(
      kFontFamily, nullptr, kFontWeight, DWRITE_FONT_STYLE_NORMAL,
      DWRITE_FONT_STRETCH_NORMAL, kBaseFontSize, L"", &text_format);
  if (FAILED(hr) || !text_format) return;

  IDWriteTextLayout* layout = nullptr;
  hr = g_dwrite_factory->CreateTextLayout(
      wtext.c_str(), static_cast<UINT32>(wtext.size()), text_format,
      100000.0f, 100000.0f, &layout);
  text_format->Release();
  if (FAILED(hr) || !layout) return;

  DWRITE_TEXT_METRICS metrics{};
  layout->GetMetrics(&metrics);

  DWRITE_LINE_METRICS line_metrics{};
  UINT32 line_count = 0;
  layout->GetLineMetrics(&line_metrics, 1, &line_count);
  float baseline = (line_count > 0) ? line_metrics.baseline : 0.0f;

  DWRITE_OVERHANG_METRICS overhang{};
  layout->GetOverhangMetrics(&overhang);
  layout->Release();

  const float ink_top = -overhang.top;
  const float ink_bottom = 100000.0f + overhang.bottom;
  r->l = -overhang.left;
  r->r = 100000.0f + overhang.right;
  r->t = baseline - ink_top;
  r->b = -(ink_bottom - baseline);
  *width = metrics.widthIncludingTrailingWhitespace;
}

#endif  // BA_ENABLE_OS_FONT_RENDERING

auto PlatformXbox::ReportFatalError(const std::string& message, bool in_top_level_exception_handler) -> bool {
  BootLog("[FATAL ERROR] %s", message.c_str());
  BombSquad::XboxConsoleRenderer::Instance().SetHalted(true, message);
  return true;
}

auto PlatformXbox::HandleFatalError(bool exit_cleanly, bool in_top_level_exception_handler) -> bool {
  BootLog("[PlatformXbox] Intercepted HandleFatalError - Halting safely on live on-screen console to prevent app closure.");
  BombSquad::XboxConsoleRenderer::Instance().SetHalted(true, "Fatal Error encountered. Process held open on live console.");
  // NEVER throw an exception across threads, as uncaught exceptions on worker threads invoke std::terminate() and kill the UWP app!
  // Instead, freeze this thread in an idle loop so the main thread's render loop can continue displaying the diagnostic console.
  while (true) {
    Sleep(500);
  }
  return true;
}

}  // namespace ballistica::core
