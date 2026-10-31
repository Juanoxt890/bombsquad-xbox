# 💣 BombSquad (UWP Port para Xbox Series S / X)

Port homebrew comunitario de **BombSquad** (y modpacks como **BSWorld**) para la familia de consolas **Xbox Series S** y **Xbox Series X** mediante **UWP (Universal Windows Platform)** y **Xbox Dev Mode**.

---

## 🏗️ Arquitectura Técnica

1. **Plataforma Objetivo:** `Windows.Xbox` (Xbox Series S / X en Modo Desarrollador).
2. **Capa Gráfica:** **ANGLE (OpenGL ES ➔ Direct3D 11)**. Traduce las llamadas gráficas nativas de Ballistica/BombSquad a DirectX 11, permitiendo renderizado a 4K 60fps/120fps en la consola.
3. **Capa de Control y Ventana:** **SDL2 para UWP (WinRT)**. Mapea directamente los mandos inalámbricos de Xbox mediante la API moderna `Windows.Gaming.Input`.
4. **Empaquetado:** Paquete `.msix` firmado para su instalación directa a través del **Xbox Device Portal**.

---

## 🚀 Cómo compilar el paquete con GitHub Actions

1. Sube este repositorio a tu cuenta de GitHub:
   ```bash
   git add .
   git commit -m "feat: initial xbox uwp port scaffolding"
   git push -u origin main
   ```
2. En GitHub, entra en la pestaña **Actions**.
3. Selecciona el flujo de trabajo **Build Xbox Series S/X UWP Package** y pulsa en **Run workflow**.
4. Al finalizar la compilación (unos minutos), descarga el artefacto **BombSquad-Xbox-Series-MSIX**:
   * `BombSquad_Xbox_x64.msix` (Juego empaquetado para Xbox).
   * `BombSquadCertificate.cer` (Certificado de seguridad para la consola).

---

## 🎮 Cómo instalarlo en tu Xbox Series S / X

### 1. Activar Xbox Dev Mode
1. En tu consola Xbox, abre la tienda y busca la app **Xbox Dev Mode**.
2. Sigue las instrucciones para vincular tu consola con tu cuenta de Microsoft Partner (coste único de ~$19 USD).
3. Reinicia la consola en **Modo Desarrollador**.

### 2. Abrir el Xbox Device Portal desde tu Mac o PC
1. En la pantalla de inicio de Dev Mode, anota la dirección IP y puerto que muestra la consola (ej. `https://192.168.1.50:11443`).
2. Abre esa dirección en tu navegador (Safari o Chrome) desde tu Mac.
3. Si el navegador advierte del certificado autofirmado, pulsa en *Avanzado > Continuar*.

### 3. Instalar el Certificado y el Juego
1. En el menú lateral izquierdo del Device Portal, haz clic en **My games & apps**.
2. Pulsa en el botón **Add**.
3. Selecciona el archivo `BombSquad_Xbox_x64.msix`.
4. En la sección de dependencias o certificados, selecciona e instala `BombSquadCertificate.cer`.
5. Haz clic en **Deploy**.
6. Una vez completado, el juego aparecerá en el menú de juegos de tu Xbox listo para jugar con tus mandos.
