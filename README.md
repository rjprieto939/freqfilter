# FreqFilter

Ecualizador paramétrico VST3 de 8 bandas para **Windows** y **macOS** (Intel y Apple Silicon), probado para funcionar en FL Studio, Studio One y Ableton Live.

## Funciones

- **8 bandas** totalmente paramétricas, con latencia cero
- **8 formas de filtro**: Bell, Low Shelf, Low Cut, High Shelf, High Cut, Notch, Band Pass y Tilt Shelf
- **Pendientes** de 6, 12, 18, 24, 36, 48, 72 y 96 dB/oct para los cortes (Butterworth; la Q añade resonancia)
- **Ubicación estéreo por banda**: Stereo, Left, Right, Mid o Side
- **Analizador de espectro** en tiempo real (Pre, Post o Pre+Post) con pendiente de 4.5 dB/oct
- **Gain Scale** (0–200 %) para escalar todas las ganancias a la vez, y **Output Gain**
- Medidor de salida estéreo, deshacer/rehacer, rango de pantalla de 3/6/12/30 dB y ventana redimensionable
- Cambios de parámetros suavizados (sin clics) y automatización completa en el DAW

## Uso

| Acción | Resultado |
|---|---|
| Doble clic en un área vacía | Crea una banda (por debajo de 40 Hz crea un Low Cut y por encima de 14 kHz, un High Cut) |
| Arrastrar un nodo | Ajusta la frecuencia y la ganancia (en los cortes, notch y band pass, el arrastre vertical ajusta la Q) |
| Shift + arrastrar | Ajuste fino |
| Ctrl/Cmd + arrastrar | Bloquea la frecuencia |
| Rueda del ratón sobre un nodo | Ajusta la Q |
| Doble clic en un nodo | Activa o desactiva la banda (bypass) |
| Alt + clic en un nodo | Borra la banda |
| Clic derecho en un nodo | Menú con forma, pendiente, ubicación estéreo, bypass y borrar |
| Doble clic en una perilla | Vuelve al valor por defecto |

## Descarga

Cada vez que se sube un cambio a `main`, GitHub Actions compila el plugin y lo publica en la sección **Releases** del repositorio (también aparece como *artifact* en la pestaña **Actions**).

### Instalación en Windows
Descomprime `FreqFilter-VST3-Windows.zip` y copia la carpeta `FreqFilter.vst3` a:
```
C:\Program Files\Common Files\VST3\
```

### Instalación en macOS
Descomprime `FreqFilter-VST3-macOS.zip`, copia `FreqFilter.vst3` a `/Library/Audio/Plug-Ins/VST3/` y luego ejecuta este comando en Terminal (el plugin no está firmado por Apple):
```
sudo xattr -cr /Library/Audio/Plug-Ins/VST3/FreqFilter.vst3
```

Después, vuelve a escanear los plugins en el DAW:
- **FL Studio**: Options → Manage plugins → Find plugins
- **Studio One**: Options → Locations → VST Plug-Ins → Reset Blocklist / Scan
- **Ableton Live**: Settings → Plug-Ins → activa "Use VST3 Plug-In System Folders" → Rescan

## Compilar manualmente

Necesitas CMake ≥ 3.22 y Visual Studio 2022 (Windows) o Xcode (macOS). JUCE se descarga automáticamente.

```
cmake -B build
cmake --build build --config Release --target FreqFilter_VST3
```

El plugin queda en `build/FreqFilter_artefacts/Release/VST3/FreqFilter.vst3`.

## Licencia

Construido con [JUCE 8](https://juce.com), que se distribuye bajo AGPLv3 o bajo una licencia comercial de JUCE (gratuita para ingresos menores a cierto umbral). Revisa sus términos antes de distribuir el plugin comercialmente.
