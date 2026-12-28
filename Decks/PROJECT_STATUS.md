# VM LIVE STUDIO - Estado del proyecto

## Etapas
| # | Etapa | Estado |
|---|---|---|
| 1 | Imagen de referencia | Hecha (docs/VM_LIVE_STUDIO_referencia.png) |
| 2 | Estructura del proyecto | Hecha |
| 3 | Aplicación base | Hecha en código; FALTA comprobarla en Windows |
| 4 | Diseño de la interfaz gráfica | Siguiente |
| 5 | Motor de audio | Solo entrada -> monitor |
| 6 | Canal vocal | Pendiente |
| 7 | Auto-Tune | Hecho; FALTA ajustarlo escuchando una voz real |
| 8 | Reproductores A/B | Hecho (cargar, play, volumen, crossfader); FALTA probar en Windows |
| 9 | Analizador BPM y tonalidad | Pendiente |
| 10 | Separación de stems | Pendiente |
| 11 | DJ Effects | Pendiente |
| 12 | Mezclador | Pendiente |
| 13 | Biblioteca y presets | Pendiente |
| 14 | Integración y pruebas | Pendiente |
| 15 | Instalador Windows | Pendiente |

## Qué funciona
- Ventana principal con la distribución y colores de la referencia.
- Selección de driver, entrada, salida, frecuencia de muestreo y buffer.
- Primer arranque en Windows: prefiere ASIO y, si no hay, WASAPI.
- Monitor de micrófono en tiempo real con fader (apagado al abrir, rampa sin clics).
- Medidores de entrada y salida.
- Barra con latencia informada por el driver y uso de CPU.
- Guarda el dispositivo de audio y el nivel del monitor.

## Comprobado
- Compila y arranca en Linux (GCC, JUCE 9.0.7).
- 6 pruebas del motor de audio superadas (señales sintéticas).

## NO comprobado
- Compilación con Visual Studio / MSVC.
- ASIO, WASAPI, micrófono real y latencia real.

## Decisiones y riesgos para etapas futuras
- Stems: necesitará un modelo de IA (por ejemplo Demucs con ONNX Runtime).
  Los modelos habituales dan voz, batería, bajo y "otros"; separar voz principal
  de coros requiere un segundo modelo y su calidad varía según la canción.
- Auto-Tune: DSP propio; habrá que ajustarlo escuchando con una voz real.
- Licencias: JUCE es AGPLv3 o licencia comercial. Si se distribuye la app sin
  publicar el código fuente hay que revisar la licencia comercial de JUCE y
  las condiciones de ASIO (Steinberg).
- VST3: el motor (src/audio) no depende de la interfaz.

## Archivos
    CMakeLists.txt
    src/Main.cpp               arranque y ventana
    src/audio/AudioEngine.h    motor de audio
    src/audio/AutoTune.h       correccion de tono
    src/audio/Deck.h           reproductor A/B
    src/ui/DeckPanel.h         controles del reproductor
    src/ui/MainComponent.*     interfaz y configuración
    src/ui/Theme.h             colores
    src/ui/LevelMeter.h        medidor
    tests/EngineTests.cpp      pruebas
    docs/                      imagen de referencia y su fuente
