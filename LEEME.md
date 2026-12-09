# NOISE CLEAN — limpiador de voz (v1.2)

## Compilar (igual que FRISAO)
1. Crea un repo nuevo en GitHub (p. ej. `noise-clean`) y sube **todo** esta carpeta, incluida `.github/workflows/build-mac.yml`.
2. En la pestaña **Actions** espera a que termine "Build NOISE CLEAN (Mac universal)".
3. Descarga el artefacto `NOISE-CLEAN-mac-universal`. Trae:
   - `NOISE CLEAN.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
   - `NOISE CLEAN.component` (AU) → `~/Library/Audio/Plug-Ins/Components/`
4. Si macOS lo bloquea: `xattr -dr com.apple.quarantine "~/Library/Audio/Plug-Ins/VST3/NOISE CLEAN.vst3"`
5. En FL Studio: Options → Manage plugins → Find more plugins.

## Controles
| Control | Qué hace |
|---|---|
| **NOISE** | Volumen del ruido de fondo (OFF = eliminado) |
| **VOICE** | Volumen de la voz limpia |
| **VOICE REVERB** | Volumen de la reverb/eco de la habitación (OFF = voz seca) |
| **S / M** | Escuchar solo esa parte / silenciarla |
| **LEARN** | Actívalo en un trozo con **solo ruido** (antes de que cante), luego desactívalo: el perfil queda guardado en el proyecto |
| **CLEAR** | Borra el perfil aprendido y vuelve al modo automático |
| **TRY** | Usa la red neuronal RNNoise para detectar el ruido (mejor con ventiladores, tráfico, calle). Funciona a 44.1 y 48 kHz |
| **Power** (junto al título) | Enciende/apaga el plugin sin cambiar la latencia, para comparar |
| **100% / 125% / 150%** | Tamaño de la ventana (se guarda con el proyecto) |
| **LINK** (entre las perillas) | Enlaza NOISE y VOICE REVERB: al mover una, la otra se mueve lo mismo |
| **Auriculares** | Escuchas solo lo que el plugin está quitando, para comprobar que no se come la voz |

Con NOISE, VOICE y VOICE REVERB a 0 dB el plugin es transparente (no cambia nada).
Latencia: 1472 muestras (~31 ms a 48 kHz), siempre la misma con o sin TRY; FL Studio la compensa sola.

El punto azul del título y la línea azul sobre las perillas laten cuando detectan voz. Con **S** activo, el borde de esa perilla se ilumina en azul.

Incluye RNNoise (Xiph.Org / Mozilla, licencia BSD, ver `ThirdParty/rnnoise/COPYING`).

Las "S" y las respiraciones se protegen automáticamente para que la voz no pierda brillo.
Al pasar el ratón por una perilla grande se ve su valor en el centro.
