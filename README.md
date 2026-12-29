# 💣 BombSquad (Native Xbox Series S / X Port)

> **English summary:** A native, high-performance port of the open-source game **BombSquad** (BallisticaKit) to **Xbox Series X|S**, built as a UWP app for Xbox Developer Mode. It renders at native **4K UHD** with an unlocked framerate (**500+ FPS** in Game Mode) via Google ANGLE (OpenGL ES 3.0 over Direct3D 11), supports up to **8 Xbox controllers** through `Windows.Gaming.Input`, spatial audio via OpenAL Soft, and an embedded **CPython 3.13** runtime for scripts and mods. Builds are fully automated with GitHub Actions, producing a signed `.msix` package, and deployment to a console is scripted (`deploy_xbox.py`). Verified on real Xbox Series X hardware. Maintained by Juan Carlos Callejas Alamilla ([@Juanoxt890](https://github.com/Juanoxt890)). MIT licensed, following the original [BallisticaKit](https://github.com/efroemling/ballistica) license. Full documentation below (Spanish).

---

[![Build & Package BombSquad UWP](https://github.com/Juanoxt890/bombsquad-xbox/actions/workflows/build_xbox.yml/badge.svg)](https://github.com/Juanoxt890/bombsquad-xbox/actions/workflows/build_xbox.yml)
[![Version](https://img.shields.io/badge/version-1.9.5.0-blue.svg)](https://github.com/Juanoxt890/bombsquad-xbox/releases)
[![Platform](https://img.shields.io/badge/platform-Xbox%20Series%20X%20%7C%20S-green.svg)](https://www.xbox.com)
[![DirectX](https://img.shields.io/badge/graphics-Direct3D%2011%20(ANGLE)-orange.svg)](https://chromium.googlesource.com/angle/angle)
[![FPS](https://img.shields.io/badge/framerate-500%2B%20FPS%20(Game%20Mode)-red.svg)](#-rendimiento-verificado)

Port nativo de alto rendimiento de **BombSquad** (BallisticaKit `v1.7.63+`) para las consolas **Xbox Series X** y **Xbox Series S** mediante **Universal Windows Platform (UWP)** y **Xbox Developer Mode**.

---

## 🚀 Estado del Proyecto: 100% Funcional y Verificado

Este port fue probado y verificado en hardware real (**Xbox Series X**):
- ✅ **Rendimiento Máximo:** Renderizado nativo en **4K UHD** con framerate desbloqueado que supera los **500+ FPS** en Modo Game.
- ✅ **Menús Completos:** Compatibilidad completa con todos los menús desplegables y listas (`Free-for-All`, `How to Play`, `About`, `Gather`, explorador de listas de reproducción).
- ✅ **Controles de Xbox:** Soporte nativo para hasta 8 mandos Xbox mediante la API moderna `Windows.Gaming.Input`.
- ✅ **Botón B Seguro:** Intercepción de `BackRequested` de Windows para evitar que pulsar el botón B suspenda o cierre el juego.
- ✅ **Audio Espacial:** Mezcla de audio posicional y efectos mediante **OpenAL Soft** y decodificación Vorbis/Ogg multihilo.
- ✅ **Python 3.13 Incrustado:** Runtime CPython 3.13 completo empaquetado para ejecución ultra rápida de scripts y mods.

---

## 🏗️ Arquitectura Técnica

El port extiende la arquitectura modular de BallisticaKit sin alterar la lógica central del juego:

1. **`AppAdapterXbox` (`src/xbox/app_adapter_xbox.cpp`):**
   - Subclase de `ballistica::base::AppAdapter`.
   - Controla el ciclo de vida nativo de UWP (`IFrameworkView`, `CoreWindow`).
   - Inicializa **Google ANGLE (OpenGL ES 3.0 sobre Direct3D 11)** creando una superficie de renderizado nativa en 4K UHD.
   - Aplica `eglSwapInterval(0)` de forma segura en el hilo de renderizado sin tocar el GIL de Python.
2. **`PlatformXbox` (`src/xbox/platform_xbox.cpp`):**
   - Subclase de `ballistica::core::PlatformWindows`.
   - Adapta el sistema de rutas al almacenamiento aislado de UWP (`Windows::Storage::ApplicationData::Current().LocalFolder()`).
3. **Escalado de Tijera Virtual (`Scissor Scaling`):**
   - Conserva la resolución virtual base de Ballistica (`1280x720`) frente a los `3840x2160` píxeles físicos para que las áreas de recorte (`glScissor`) se proyecten con precisión matemática en cualquier resolución (1080p, 1440p, 4K).

> 📄 **Documentación para el autor original:** Consulta [docs/XBOX_UPSTREAM_PROPOSAL.md](docs/XBOX_UPSTREAM_PROPOSAL.md) para el desglose técnico detallado orientado a la contribución a BallisticaKit oficial.

---

## 🎮 Guía de Instalación en tu Xbox Series S / X

### 1. Requisitos Previos
1. Una consola **Xbox Series X** o **Xbox Series S** con **Xbox Dev Mode** activado.
2. Tu consola y tu computadora (Mac o PC) conectadas a la misma red local.

### 2. Configurar la Consola (Paso Crítico para 500 FPS)
1. En la pantalla principal de **Dev Home** en tu Xbox, ubica la lista de aplicaciones instaladas.
2. Resalta **BombSquad**, presiona el botón **Vista** (los dos cuadritos del mando) o entra en los detalles de la app.
3. Cambia la opción **App Type** de **`App`** a **`Game`**.
   > ⚠️ **IMPORTANTE:** En modo *App*, el sistema operativo limita la GPU a 60 Hz y recorta la CPU. Al cambiar a **Game**, Xbox desbloquea los 12 TFLOPs de la GPU RDNA2 y permite alcanzar más de **500 FPS**.

---

## 🛠️ Despliegue Automatizado

Puedes compilar y desplegar a tu consola directamente usando el script `deploy_xbox.py`:

```bash
python3 deploy_xbox.py
```

El script se autentica con el **Xbox Device Portal** (`https://<IP_XBOX>:11443`), detiene la versión anterior si está en ejecución, sube el paquete `.msix`, instala los certificados y dependencias `Microsoft.VCLibs`, e inicia el juego en tu pantalla.

---

## 📦 Compilación con GitHub Actions

El repositorio cuenta con un pipeline completamente automatizado en `.github/workflows/build_xbox.yml`:
1. Haz un push a `main` o ejecuta el flujo manualmente desde la pestaña **Actions**.
2. GitHub Actions compila `BallisticaKitXbox.vcxproj` con MSVC UWP x64, descarga los assets multimedia y firma el paquete con un certificado digital.
3. Al finalizar, descarga el artefacto **BombSquad-Xbox-Series-MSIX**.

---

## 📄 Licencia

Este proyecto está distribuido bajo la licencia **MIT** de acuerdo con la licencia original de [BallisticaKit](https://github.com/efroemling/ballistica).

---

## 🤝 Contributing / Contribuir

Issues and pull requests are welcome. Please include your console model (Series S or X), the app version, and steps to reproduce. For build problems, attach the GitHub Actions run link.

Se aceptan issues y pull requests. Incluye tu modelo de consola (Series S o X), la versión de la app y los pasos para reproducir el problema.

## 👤 Maintainer

**Juan Carlos Callejas Alamilla** ([@Juanoxt890](https://github.com/Juanoxt890)) — senior mobile engineer; sole maintainer of this port: Xbox platform layer, ANGLE/Direct3D 11 rendering, controller input, CI packaging and releases.
