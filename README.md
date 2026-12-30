# StreetCore MIDI

Generador de melodias y acordes MIDI (VST3 + Standalone) en C++17 / JUCE 8.0.8.

## Estructura
    CMakeLists.txt
    Source/Engine/   Theory.h, Generator.h/.cpp   (C++ puro, sin JUCE)
    Source/Plugin/   PluginProcessor, PluginEditor, PreviewSynth
    Tests/           EngineTests, ProcessorTests (host simulado)
    .github/workflows/build.yml

## Compilar en Windows (opcion A: tu PC)
Instala Visual Studio 2022 Community (carga "Desarrollo para el escritorio con C++"),
CMake 3.22+ y Git. En una terminal, dentro de la carpeta del proyecto:

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

La primera vez descarga JUCE. Resultado:
`build\StreetCoreMIDI_artefacts\Release\VST3\StreetCore MIDI.vst3`

## Compilar sin Visual Studio (opcion B: GitHub Actions)
1. Crea un repositorio y sube TODO el contenido de esta carpeta (incluida `.github`).
2. Pestana Actions > "Build Windows VST3" (corre solo al subir; o "Run workflow").
3. Descarga el artefacto `StreetCoreMIDI-Windows` y descomprimelo.

## Instalar y cargar en FL Studio
1. Copia la carpeta `StreetCore MIDI.vst3` a `C:\Program Files\Common Files\VST3\`.
2. FL: Options > Manage plugins > Find installed plugins. Marcalo como favorito.
3. Add > StreetCore MIDI (entra como generador en el Channel Rack).
4. Pulsa PLAY en el plugin, o el Play de FL: sigue su tempo y posicion.
   El boton PLAY del plugin solo actua con FL detenido.

## Mandar el MIDI a otro sinte
1. En StreetCore: icono de ajustes del wrapper (engranaje) > MIDI > Output port = 1.
2. En el sinte VST (Serum, Vital...): wrapper > MIDI > Input port = 1.
3. En StreetCore desactiva "Sonido de prueba".
4. Sintes nativos de FL: usa Patcher. En "From FL Studio" agrega Outputs > Events > MIDI Port 1
   y conectalo a la entrada de eventos del sinte.

## Pasar notas al Piano Roll
- Arrastra "ARRASTRA EL MIDI" al Channel Rack o a la Playlist, o
- "Export .MID" y luego, en el Piano Roll: menu > File > Import MIDI file.

FL llama C5 a la nota MIDI 60 (otros programas la llaman C4).

## Glide (lead G-Funk)
- Legato: las notas se solapan. Activa mono + portamento en el sinte.
- Pitch bend: solo saltos de hasta 2 semitonos; el sinte debe tener bend range = 2.
- Los "slide notes" de FL no existen en MIDI: para usarlos, activa el slide a mano
  en el Piano Roll sobre las notas marcadas en amarillo.

## Reproducir una idea
El resultado depende de controles + seed + numero de mutacion + variante.
Todo se guarda con el proyecto .flp. Para volver a una seed: escribela y pulsa Enter
(reinicia las mutaciones).

## Licencia de JUCE
JUCE se usa bajo AGPLv3 o bajo su propia licencia (hay un nivel gratuito con limite de ingresos).
Revisa sus terminos antes de distribuir el plugin.
