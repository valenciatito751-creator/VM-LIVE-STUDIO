# VM LIVE STUDIO - cómo compilar (Windows 10/11)

## Instalar una sola vez
1. Visual Studio Community 2022 o posterior, con la carga de trabajo
   "Desarrollo para el escritorio con C++" (incluye CMake).
2. Git para Windows (https://git-scm.com).

## Compilar
1. Descomprime el ZIP, por ejemplo en C:\Proyectos\VM_LIVE_STUDIO
   (ruta corta; las rutas largas pueden dar errores).
2. Abre "Developer PowerShell for VS" desde el menú Inicio.
3. Ejecuta:

       cd C:\Proyectos\VM_LIVE_STUDIO
       cmake -B build -A x64
       cmake --build build --config Release
       ctest --test-dir build -C Release --output-on-failure

   La primera vez descarga JUCE (necesita Internet y tarda varios minutos).

4. El programa queda en:
   build\VMLiveStudio_artefacts\Release\VM LIVE STUDIO.exe

Para trabajar dentro de Visual Studio, abre build\VMLiveStudio.sln (o .slnx),
marca VMLiveStudio como proyecto de inicio y pulsa F5.

## Primera prueba
1. USA AUDÍFONOS (con parlantes el micrófono se acopla).
2. Abre el programa y pulsa CONFIGURACIÓN DE AUDIO; elige tu interfaz.
3. Habla: debe moverse el medidor izquierdo.
4. Activa MONITOR: debes oírte.

Si el medidor no se mueve, revisa en Windows:
Configuración > Privacidad > Micrófono > permitir aplicaciones de escritorio.
