# PiX Pang 2.0 — port a C++

Reescritura de PiX Pang 2.0 en C++20 sobre SDL3, sin depender del intérprete de Fénix.
Genera un único ejecutable estático (sin DLLs) que usa los mismos datos del juego
(`fpg/`, `fnt/`, `wav/`, `cd-ogg/`, `tour/`, ...).

Este repositorio solo tiene el código del port, no los datos. Se clona dentro de la carpeta
del juego original ([PiX-Pang-2.0](https://github.com/cherryh4ck/PiX-Pang-2.0)) como `port/`:

```bat
cd PiX-Pang-2.0
git clone https://github.com/cherryh4ck/Pang-CPP.git port
```

## Estructura

| Carpeta | Contenido |
|---|---|
| `src/engine/` | Runtime compatible con Fénix 0.84: procesos como corrutinas, FPG/FNT, textos, colisión pixel-perfect, entrada, render, scroll, sonido (WAV/OGG/XM), archivos y `save`/`load` |
| `src/game/` | El juego traducido: un `.cpp` por archivo original (`pixpang.prg` está partido en `pixpang1..4.cpp`) |
| `src/game/globals.hpp` | Las `GLOBAL`/`LOCAL` del original |
| `src/game/procs.hpp` | Un `struct` por proceso; lo genera `tools/gen_procs.py` |
| `src/tools/fxview.cpp` | Visor de FPG y fuentes, y sandbox del runtime |
| `src/tests/fxtest.cpp` | Tests de semántica del runtime (planificador, colisiones, strings) |
| `third_party/` | `stb_image`, `stb_image_write`, `stb_vorbis` (dominio público) y `jar_xm` (WTFPL) |
| `TRADUCCION.md` | Reglas para traducir procesos de Fénix a C++ |

## Compilar (Windows)

Requisitos: Visual Studio o Build Tools (2017 o posterior) con C++, CMake ≥ 3.24 y Ninja
(`pip install --user cmake ninja` sirve; no hace falta que estén en el `PATH`). SDL3 se
descarga y compila sola la primera vez.

```bat
port\build.bat            :: Release
port\build.bat Debug
```

Los ejecutables quedan en `port/build/bin/`. Buscan los datos del juego subiendo
desde la carpeta actual o la del ejecutable hasta encontrar `fpg/pixpang.fpg`.

Para revisar que un archivo compila sin enlazar todo (útil al traducir):

```bat
port\tools\compile.bat src\game\intres.cpp
```

El código del juego (`src/game/`) se compila **sin optimizaciones** a propósito: MSVC 2019
genera mal el manejo de excepciones dentro de corrutinas grandes cuando optimiza, y eso
hacía que el juego se cerrara (por ejemplo, al morir los dos jugadores en el modo aventura).
El runtime sí se optimiza.

Si el juego se cierra con un error, el mensaje trae las direcciones del fallo
(`pixpang.exe+0x...`). Se traducen a nombres de función con el `.map` que genera el
enlazador:

```bat
python port\tools\resolve_crash.py port\build\bin\pixpang.map 0x5F9E7 0x43179
```

## Ejecutar

```bat
port\build\bin\pixpang.exe              :: el juego
port\build\bin\pixpang.exe --window     :: en ventana aunque opciones.dat diga pantalla completa
port\build\bin\fxtest.exe               :: tests del runtime
port\build\bin\fxview.exe               :: F1 FPGs, F2 fuentes, F3 sandbox
```

El juego acepta las mismas opciones que el original (`--nosound`, `--nomusic`, `--nosave`,
`--noalpha`). Para pruebas automáticas, cualquier ejecutable acepta además:

| Opción | Efecto |
|---|---|
| `--shot captura.png --frames N` | guarda la pantalla del frame N y sale |
| `--shot cap_#.png --frames 100,200-400/50` | guarda varios frames (`#` es el número de frame) y sale después del último |
| `--keys 40:28,90:57:10` | mantiene apretada la tecla 28 (Enter) en los frames 40–45 y la 57 (espacio) en los 90–99 (`frame:código[:duración]`, códigos de Fénix) |
| `--mouse 40:200:300,45:200:300:1:3` | mueve el puntero a (200, 300) en el frame 40 y aprieta el botón izquierdo en los frames 45–47 (`frame:x:y[:botones[:duración]]`) |
| `--seed N` | semilla fija para `rand()` |
| `--fast` | sin esperar entre frames |
| `--winpos x,y` | posición de la ventana (para tener dos juegos lado a lado) |

## Online para dos (agregado del port)

No existe en el original: es un extra que no cambia nada del juego cuando no se usa.

En **Jugadores**, el control del jugador 2 tiene una opción más después del ayudante:
**online** (la compu con flechas). Al tocar **JUGAR** aparece el menú de conexión:

| Opción | Qué hace |
|---|---|
| Crear partida | espera al otro jugador en el puerto 7777 (hay que abrir ese puerto TCP en el router) |
| Unirse por IP | se conecta a quien creó la partida |
| Crear sala en servidor | sin abrir puertos: un servidor relay da un código de 4 letras |
| Unirse a una sala | entra con ese código |
| Servidor | dirección del servidor relay (queda guardada en `online.cfg` junto con la última IP) |

El juego se reinicia conectado al otro. Quien crea la partida es el jugador 1 y maneja los
menús; el otro es el jugador 2 y juega con su teclado (flechas, Ctrl/espacio, Z) o su
joystick. Cada uno ve los textos en su idioma y elige su ventana o pantalla completa.

Funciona en *lockstep*: las dos máquinas corren el juego entero desde el mismo punto
(semilla, reloj del host y los archivos guardados del host: opciones, récords, tour,
partida y pantallas propias) y cada frame se pasan solo las teclas. El retraso de entrada se
calcula con el ping (2 frames en una LAN). Cada medio segundo comparan una huella del estado:
si las partidas dejaran de coincidir, la conexión se corta con un aviso y cada uno sigue solo.
El invitado no escribe nada en su disco durante la sesión.

Solo se conectan dos ejecutables compilados del mismo commit y con los mismos datos del juego.

Por línea de comandos (lo que arma el menú antes de reiniciar):

```bat
pixpang.exe --net host[:puerto]
pixpang.exe --net join:<ip>[:puerto]
pixpang.exe --net relay-host:<servidor>[:puerto]
pixpang.exe --net relay-join:<servidor>[:puerto]:<código>
```

más `--net-lang <archivo lng>`, `--net-control <0 teclado, 2 joystick>`, `--net-window <0|1>`
y `--net-log archivo` (huellas de cada frame, para depurar).

El servidor relay (`pixpang-relay [puerto]`, 7778 por defecto) es un programa aparte sin SDL
que solo empareja y reenvía bytes. Está escrito para compilar también en Linux (sin probar
todavía):

```sh
cmake -S port -B build-relay -DPIXPANG_RELAY_ONLY=ON && cmake --build build-relay
```

## Cómo se traduce un proceso de Fénix

```cpp
// Process bola(x, y, tamano, lao)  ->  un struct con una corrutina (en procs.hpp)
fx::Task Bola::run() {
    int grav = 0;                                     // PRIVATE grav;
    while (ready == 0) co_await frame();              // While(ready==0) Frame; End
    if ((toca = collision<Bloques>())) { ... }        // If(toca=collision(Type bloques))
    if (P(toca).y < y) ...                            // toca.y
    co_await frame(velocidad);                        // Frame(velocidad);
}
int id = spawn<Bola>(400, 100, 4, 0);                 // bola(400,100,4,0);
```

Ojo con la lógica de Fénix (heredada de DIV): una condición es verdadera si el valor es
**impar**, `AND`/`OR` son operaciones de bits sin cortocircuito y `NOT` es `~x`. Los detalles
están en `TRADUCCION.md`.

## Diferencias con el original

El port intenta comportarse exactamente como Fénix 0.84 (orden de ejecución de procesos,
`rand` de msvcrt, ritmo de frames en milisegundos enteros, colisión pixel a pixel, lógica
"impar = verdadero"...). Estas diferencias son deliberadas:

- **`--window`** gana sobre `opciones.dat`; en el original la opción guardada la pisaba.
- **Textos en UTF-8**: `france.lng` y `portuguese.lng` están guardados en UTF-8 y el original
  mostraba sus tildes como dos caracteres raros ("PleinÃ©cran"). Acá se ven bien.
- **CD de audio**: no hay lectora, así que siempre se usa la banda sonora en OGG (lo mismo
  que hacía el original cuando no encontraba el CD).
- **Memoria**: cargar dos veces el mismo FPG o imagen reutiliza lo ya cargado. El original
  recargaba el fondo en cada nivel sin liberarlo nunca.
- **Dibujo**: los sprites rotados, escalados y translúcidos los dibuja la GPU, así que algún
  pixel del borde puede diferir del rasterizador de Fénix. La colisión no cambia: se sigue
  calculando pixel a pixel en la CPU.

## Licencias

El runtime reproduce comportamiento de Fénix 0.84 (GPL v2 o posterior): la fuente de
sistema (`src/engine/sysfont.inc`) y varios cálculos vienen de su código. El orden de
`qsort` viene de Wine (LGPL). Si se publica el port, tiene que ir bajo GPL.
