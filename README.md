# OverlordMOH

Cliente para Medal of Honor: Allied Assault, hecho sobre [OpenMoHAA](https://github.com/openmoh/openmohaa) 0.82.1. Entra a los servidores MOHAA 1.11 de la comunidad. Todavía no entra a los servidores protegidos por Overlord.

Necesitas tener el juego original: este repositorio no incluye ningún archivo de Medal of Honor.

## Qué agrega

- Menú principal, navegador de servidores y selección de equipo nuevos.
- Marcador, barra de rondas, minimapa, avisos y pantalla de fin de partida.
- HUD que se puede mover y ajustar, con perfiles guardados (F8).
- Vista de espectador en primera persona.
- Texturas HD y 4K, que el juego genera a partir de las suyas.
- Cuenta de Overlord opcional, que se acepta en el navegador.

## Compilar en Windows

Con Visual Studio 2022 y sus herramientas de C++ y CMake:

    compilar.bat

Deja `openmohaa.exe`, `cgame.dll` y `game.dll` dentro de `compilacion`. Junto a ellos van:

- `SDL2.dll`, de `code/thirdparty/libs/win64`.
- `OpenAL64.dll`, que es `soft_oal.dll` de [OpenAL Soft 1.24.3](https://github.com/kcat/openal-soft/releases/tag/1.24.3) con otro nombre.

Para usar los archivos de tu juego sin copiarlos:

    openmohaa.exe +set fs_basepath "C:\ruta\de\MOHAA" +set fs_homepath "C:\ruta\para\tus\ajustes"

Las imágenes y letras de la interfaz se dibujan en `interfaz/recursos.html`. Si cambias ese archivo, ejecuta `cargo run` en `interfaz/generador` (usa Google Chrome) y vuelve a compilar.

## Licencia

GPL versión 2, igual que OpenMoHAA: ver [COPYING.txt](COPYING.txt). El historial de este repositorio muestra qué se cambió y cuándo. Las bibliotecas de `code/thirdparty` conservan sus propias licencias.

El texto original de OpenMoHAA está en [README-OpenMoHAA.md](README-OpenMoHAA.md).

Medal of Honor es una marca de Electronic Arts. Este proyecto no está afiliado a Electronic Arts ni a OpenMoHAA.
