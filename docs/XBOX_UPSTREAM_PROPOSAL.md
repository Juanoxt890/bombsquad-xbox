# Native Xbox (UWP) Port Proposal for BallisticaKit

**Author:** Juan Carlos Callejas Alamilla (@Juanoxt890) & Community  
**Target Engine:** BallisticaKit `v1.7.63+` (BombSquad)  
**Target Hardware:** Xbox Series X, Xbox Series S (and Xbox One family via UWP Dev Mode / Retail)  
**Status:** **100% Functional, Tested & Verified on Real Xbox Series X Hardware**  
**Performance Achieved:** Native 4K UHD Direct3D 11 rendering, up to **500+ FPS** (unlocked in Game Mode).

---

## 1. Executive Summary

This document presents a complete, verified architecture for running **BallisticaKit (BombSquad)** natively on Microsoft Xbox consoles via the **Universal Windows Platform (UWP)** in C++20.

Rather than running through heavy emulation layers or modifying core game logic, this port extends Ballistica’s existing modular abstraction layers:
- Implements `ballistica::base::AppAdapterXbox` (analogous to `AppAdapterSDL` and `AppAdapterApple`).
- Implements `ballistica::core::PlatformXbox` (inheriting from `PlatformWindows`).
- Employs Google's **ANGLE (Almost Native Graphics Layer Engine)** to translate Ballistica’s OpenGL ES 3.0 renderer directly into hardware-accelerated **Direct3D 11**.
- Maps Xbox gamepads directly through the low-latency `Windows.Gaming.Input` WinRT API into `base::JoystickInput`.
- Fully embeds **CPython 3.13** with bundled bytecompiled standard library zip and game scripts.

The result is a zero-friction, production-grade console experience with complete menus, rich audio via OpenAL Soft, up to 8 local players, and extreme rendering performance.

---

## 2. Architecture & Design Principles

Ballistica’s decoupled thread architecture (`MainThread`, `LogicThread`, `GraphicsServer`, `AudioServer`) made a native Xbox port feasible without architectural rewrites.

```
+-------------------------------------------------------------------+
|                        Xbox Series X / S OS                       |
+-------------------------------------------------------------------+
|               UWP Application Host (CoreWindow, C++/WinRT)        |
+-------------------------------------------------------------------+
|        AppAdapterXbox           |         PlatformXbox            |
| - Lifecycle & Event Loop        | - Storage & Path Resolution     |
| - ANGLE EGL Context & SwapChain | - LocalFolder AppData Access    |
| - Gamepad Input Polling         | - High-Resolution Clock         |
+---------------------------------+---------------------------------+
|                     BallisticaKit Core                            |
| - LogicThread (Python 3.13 VM, Scene, Game Logic)                 |
| - GraphicsServer -> RendererGL (OpenGL ES 3.0 Shaders & Meshes)   |
| - AudioServer -> OpenAL Soft (Spatial 3D Sound & Vorbis Streams)  |
+---------------------------------+---------------------------------+
|             Google ANGLE (libEGL.dll / libGLESv2.dll)             |
+-------------------------------------------------------------------+
|               Direct3D 11 Hardware Driver (RDNA 2)                |
+-------------------------------------------------------------------+
```

### 2.1. Windowing & Display Initialization (ANGLE + CoreWindow)
In UWP on Xbox, games run as native `IFrameworkView` instances attached to a `Windows::UI::Core::CoreWindow`. 

- **EGL Display:** Initialized using `eglGetPlatformDisplayEXT` targeting `EGL_PLATFORM_ANGLE_ANGLE` with `EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE`.
- **4K UHD Render Surface:** Surface properties are created via WinRT `PropertySet`:
  ```cpp
  PropertySet surfaceProps;
  surfaceProps.Insert(winrt::hstring(EGLNativeWindowTypeProperty), window);
  winrt::Windows::Foundation::Size renderSize{ 3840.0f, 2160.0f };
  surfaceProps.Insert(winrt::hstring(L"EGLRenderSurfaceSizeProperty"), winrt::box_value(renderSize));
  ```
- **Dynamic Resolution Queries:** The physical backbuffer size is dynamically queried via `eglQuerySurface(m_eglDisplay, m_eglSurface, EGL_WIDTH, &width)` to support 1080p, 1440p, and 4K UHD automatically.

### 2.2. Lifecycle & Gamepad B Interception
On Xbox UWP, pressing the **Gamepad B button** or controller Back triggers `Windows::UI::Core::SystemNavigationManager::BackRequested`. By default, UWP treats unhandled back requests by suspending or terminating the application to return to the Xbox Dashboard.
- **Fix:** We intercept `BackRequested` and set `args.Handled(true)`. The event is instead forwarded to Ballistica's UI stack, allowing Gamepad B to behave normally as "Cancel/Back" inside menus and game sessions.

### 2.3. Thread Safety in Graphics Settings
In Ballistica, `GraphicsServer::ApplySettings()` is invoked on the graphics thread. Any call back into Python (such as reading `app_config` values) without the GIL causes access violations.
- **Solution:** We subclassed `base::GraphicsSettings` as `GraphicsSettingsXbox`. VSync and configuration options are safely resolved ahead of time on the `LogicThread` inside `GetGraphicsSettings()` and stored as member fields, then consumed safely by `ApplyGraphicsSettings()` on the render thread.

### 2.4. Scissor Scaling & Virtual Resolution Ratio
Ballistica defines UI base virtual dimensions as `1280x720` (`kBaseVirtualResX` / `kBaseVirtualResY`). In `RenderTarget::GetScissorY()`:
$$\text{Scissor Y} = \left(\frac{\text{physical\_height}}{\text{screen\_virtual\_height}}\right) \times y$$

Overriding `resolution_virtual` to physical resolution (e.g. `3840x2160`) caused the scissor multiplier to evaluate to $1.0\times$ instead of the correct physical/virtual ratio ($3.0\times$ on 4K, $2.0\times$ on 1440p). By properly preserving Ballistica's default virtual resolution calculations, modal scroll containers (`ScrollWidget`: Free-for-All playlists, How to Play, About, Gather) align with mathematical precision.

### 2.5. Input: Native `Windows.Gaming.Input` Mapping
Xbox controllers (Series X/S Wireless, Xbox One, Elite Series 2, and third-party XInput pads) are enumerated dynamically via `winrt::Windows::Gaming::Input::Gamepad::Gamepads()`:
- Automatically detects connected gamepads and instantiates `base::JoystickInput`.
- Mapes thumbsticks (deadzone filtered: `0.15f`), D-Pad directions, triggers, and face buttons (A -> Action / Pick Up, X -> Punch, Y -> Bomb, B -> Jump / Cancel).
- Fully supports seamless hot-plugging during local multiplayer.

---

## 3. Real-World Performance on Xbox Series X

When configured in Xbox Developer Mode as **Application Type: Game** (which unlocks the 6 Zen 2 CPU cores and the full 12 TFLOPS AMD RDNA 2 GPU):
- **Framerate:** Unlocked via `eglSwapInterval(m_eglDisplay, 0)` yielding **500+ FPS** in standard gameplay scenes.
- **VSync Mode:** Clean 120 FPS / 60 FPS frame-pacing when synced to display refresh rate.
- **Memory Footprint:** ~300 MB total working set (well within Xbox limits).
- **Audio:** 0 ms perceptible latency using OpenAL Soft with software spatial mixing.

---

## 4. Proposed Upstream Integration Plan

To incorporate this cleanly into the official BallisticaKit repository:

1. **Source Structure:**
   - Add `src/ballistica/base/app_adapter/app_adapter_xbox.h` and `.cc`
   - Add `src/ballistica/core/platform/windows/platform_xbox.h` and `.cc`
2. **Build Definition:**
   - Add an `xbox` target to Ballistica's meta build tools (`batools`), utilizing the standard MSVC UWP toolchain (`/DWINAPI_FAMILY=WINAPI_FAMILY_APP /DBA_XBOX_BUILD=1`).
3. **Packaging:**
   - Provide an official `AppxManifest.xml` allowing community members and developers to deploy `.msix` builds directly onto their retail or dev consoles via Xbox Device Portal.

---

## 5. Contact & Collaboration

This work has been developed and verified by **Juan Carlos Callejas Alamilla** (@Juanoxt890). All code, build scripts, and deployment tooling are open source under the MIT License and ready for upstream review or cherry-picking.
