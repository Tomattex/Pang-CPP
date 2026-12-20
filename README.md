# PiX Pang 2.0 — port a C++
**AI slop ai slop ai slop!!! hecho por mera diversión nada más ;)**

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
| `src/engine/` | Runtime compatible con Fénix 0.84: procesos como corrutinas, FPG/FNT, textos, colisión pixel-perfect, entrada, render por software como el de Fénix, scroll, sonido (WAV/OGG/XM), archivos y `save`/`load` |
| `src/game/` | El juego traducido: un `.cpp` por archivo original (`pixpang.prg` está partido en `pixpang1..4.cpp`) |
| `src/game/globals.hpp` | Las `GLOBAL`/`LOCAL` del original |
| `src/game/procs.hpp` | Un `struct` por proceso; lo genera `tools/gen_procs.py` |
| `src/launcher/` | El launcher: abre el juego o una versión anterior y cambia algunos ajustes |
| `src/fxi/` | Intérprete de Fénix 0.83/0.84 para las versiones anteriores (`.dcb`) |
| `src/tools/fxview.cpp` | Visor de FPG y fuentes, y sandbox del runtime |
| `src/tests/fxtest.cpp` | Tests de semántica del runtime (planificador, colisiones, strings) |
| `third_party/` | `stb_image`, `stb_image_write`, `stb_vorbis` (dominio público), `jar_xm` (WTFPL) y el `jconfig.h` de libjpeg; SDL3, libxmp-lite (MIT, música `.it`) y la libjpeg 6b del IJG (fondos JPG) se bajan al configurar |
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

## Linux

Cada cambio se compila en Ubuntu 22.04 (`.github/workflows/game-linux.yml`), con SDL3 y la
biblioteca de C++ enlazadas dentro, así que los programas corren en cualquier distribución de
glibc 2.35 en adelante con X11 o Wayland y PulseAudio, PipeWire o ALSA. Después se prueban de
verdad sin pantalla contra los datos del repo del juego: la prueba de regresión (60 capturas,
la 2.0 traducida contra la original en el intérprete) y el launcher. El resultado queda para
bajar en la página de esa corrida de Actions, en **Artifacts**: `pixpang-linux-x86_64.tar.gz`,
con `pixpang`, `pixpang-launcher` y `pixpang-fxi` para copiar en la carpeta del juego.

Para compilarlo a mano: g++ 12 o posterior, CMake ≥ 3.24, Ninja y las cabeceras de X11,
Wayland y ALSA/PulseAudio que pide SDL3 (la lista está en el workflow), y

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

En Linux los nombres de archivo distinguen mayúsculas y el juego se hizo para Windows: las rutas
del juego que no existen tal cual se buscan sin importar mayúsculas.

## Ejecutar

```bat
port\build\bin\pixpang-launcher.exe     :: el launcher (lo que abre un jugador)
port\build\bin\pixpang-fxi.exe juego.dcb :: una versión anterior, en el intérprete de Fénix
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
| `--keys 40:28,90:57:10` | mantiene apretada la tecla 28 (Enter) en los frames 40–45 y la 57 (espacio) en los 90–99 (`frame:código[:duración[:ascii]]`, códigos de Fénix; con `ascii` además escribe ese carácter) |
| `--mouse 40:200:300,45:200:300:1:3` | mueve el puntero a (200, 300) en el frame 40 y aprieta el botón izquierdo en los frames 45–47 (`frame:x:y[:botones[:duración]]`) |
| `--seed N` | semilla fija para `rand()` |
| `--fast` | sin esperar entre frames |
| `--winpos x,y` | posición de la ventana (para tener dos juegos lado a lado) |
| `--paced` | con `--shot`, igual respeta el ritmo de 60 frames por segundo (los timers siguen avanzando un frame entero) |

## Launcher (agregado del port)

`pixpang-launcher.exe` es lo que abre un jugador. Es una sola pantalla armada con piezas del
juego: una foto de nivel (a media luz, para que se lea el menú) dentro del marco de madera, la
barra de piedra con Pix y Pux, el logo PIXPANG y paneles como los del menú principal, con bolas
que rebotan y se dividen como las del juego (un clic las revienta). Corre sobre el mismo
runtime, así que se dibuja igual que el juego, con el puntero y los sonidos del menú.

- **Paneles**: **play** abre el juego, **online** lo abre directo en la pantalla Online y
  **replays** en sus repeticiones (con `--online=`, como al volver de ver una). Los títulos
  "online" y "replays" están hechos con las letras de "options" y "players": se toma el blanco
  de cada letra y se le dibuja de nuevo el borde azul.
- **Ajustes**, como las filas de la pantalla de opciones: el apodo online (`online.cfg`),
  pantalla completa (el byte `ventana` de `opciones.dat`, que nunca crea: sin él el juego
  arranca con el tutorial; mientras tanto se pasa `--window`) y colores de 16 bits
  (`video.cfg`, que el launcher también aplica a sí mismo). Los textos salen del `.lng` del
  idioma del juego.
- **Versión**: la 2.0 del port ("2.0 (2026 C++ Port)"), la 2.0 original (el `pixpang.dcb` de
  la carpeta del juego en el intérprete, con las mismas partidas y opciones) o cualquiera de
  `versiones/` (ver abajo); un clic pasa a la siguiente y queda guardada en `launcher.cfg`. Con otra versión, **play** la abre en el
  intérprete con los ajustes de pantalla completa y 16 bits, y **online**/**replays** se apagan
  (son de la 2.0 del port).
- **Música**: suena la del menú de la versión elegida, la misma canción que carga su menú
  (`menu.ogg` de la 2.0; `titulo.ogg` de la 1.0 y la demo; `6.ogg`, `5.ogg` o `23.ogg` de las
  1.6; la de BennuGD, Super Pang...; a la 1.5 le falta la suya y suena la de la 2.0), y cambia
  con la versión. La fila **Música** la apaga (`musica=` en `launcher.cfg`). El launcher suena
  más bajo que el juego: los efectos al 40 % y la música al 45 %.
- **Vistazo online**: debajo del panel online, una línea que va cambiando: cuántas partidas hay
  para unirse y cuántas en juego, y quién va primero en el ranking de cada modo, con su bandera.
  Le pregunta al servidor de partidas (`servidor=` de `online.cfg`, o el de siempre) cada medio
  minuto; si no contesta, no se muestra nada.
- **Joystick**: con cualquier gamepad que SDL conozca, la cruceta o el stick izquierdo saltan
  entre los paneles, las filas y los enlaces (el puntero va ahí), A o Start eligen y B cancela
  el apodo que se está escribiendo (para escribirlo hace falta el teclado). El teclado y el mouse
  siguen igual.
- **Barra de piedra**: enlaces a pix.toms3.cc y a PiXJuegos.

## Otras versiones (agregado del port)

Las versiones anteriores de PiX Pang no están traducidas: corren tal como se compilaron, en
`pixpang-fxi.exe` (`src/fxi/`), un intérprete del bytecode de Fénix 0.83, 0.84 y 0.93 y de
BennuGD 1.0, hecho sobre el mismo runtime. Es el `i_main.c` de Fénix 0.83b (el fuente más cercano al 0.84 que las compiló):
cada proceso del `.dcb` es un proceso del planificador del port, sus variables predefinidas
(`x`, `graph`, `father`, `mouse.x`, `timer[]`...) son los campos y globales del runtime
(encontrados por nombre en las tablas del `.dcb`) y las funciones del sistema son las mismas
que usa la 2.0. Así que dibujo, colisiones, sonido y orden de los procesos ya están comprobados.

```bat
pixpang-fxi.exe "versiones\PiX Pang 1.6d\pixpang.dcb" [--window] [--colores16]
```

- **Comprobado**: con el `pixpang.dcb` original de la 2.0 da los mismos cuadros, píxel a píxel,
  que la 2.0 traducida (intro, menú y 4 minutos de demos). Pantallas de la 1.0 y la 1.6d dan
  iguales a las de su intérprete original (con `--colores16`). Para repetirlo después de tocar
  el motor, el intérprete o la traducción: `python tools/regresion.py <carpeta del juego>`
  corre los dos con la misma semilla y compara 60 capturas (intro, título y demos) sin guardar
  nada; sale con error si alguna difiere.
- **`versiones/`**: una carpeta por versión, con su `.dcb` y sus datos (sin los ejecutables
  viejos). Cada una guarda sus opciones y récords en su carpeta (la 2.1, como la original, en
  `%APPDATA%\.PiXJuegos\PiXPang`). Corren las dos demos 0.6 de 2003, 1.0, 1.5, 1.6b, 1.6c,
  1.6d, PiX Super Pang 2.0, las dos 2.1 (Fénix y BennuGD) y la pre-2.1 de GitHub (BennuGD).
- **Demos 0.6 (Fénix 0.83)**: sus `.dcb` no traen los nombres de las variables, así que las
  predefinidas van en los lugares fijos de 0.83 (otro orden que en 0.84), con su propia tabla de
  funciones; y como 0.83 dibujaba la pantalla entera en cada cuadro, sin zonas, se dibuja así.
  Usan `FADE()` (en 16 bits, aplicado a la pantalla ya dibujada mientras dura, como
  `gr_fade16()`) y `LOAD_MAP()`. Sus instaladores (Inno Setup 4.0.5) guardan los nombres de
  los archivos en la cabecera, comprimida en bloques de 4 KB con un CRC delante de cada uno.
- **Fuentes FNX**: las de 1.0 a 1.6c y Super Pang son de 1 bit; se pintan con el color del
  texto y, como en Fénix, leen el texto como DOS (`dos_to_win`).
- **Música `.it`** (la de los jefes de la 1.0): con libxmp-lite, configurada como SDL_mixer
  configuraba MikMod para Fénix (sin interpolación, separación estéreo completa, volumen
  general 96/128, la canción termina al final y la vuelta la empieza de nuevo).
- **2.1 (Fénix 0.93)**: su `.dcb` (versión 0x0600) numera las instrucciones de otra forma; se
  traduce al cargarlo. Cambia algo más que los números: NOT/AND/OR/XOR pasan a ser lógicos
  (los de bits son otros), los saltos miran el valor entero, un proceso muerto se detiene en
  el acto (dormido sigue hasta su FRAME), y una función que no usa FRAME ni locales no es un
  proceso: corre dentro del que la llama. También cada fuente usa su propia paleta, las líneas
  de los archivos llegan sin el salto y `get_id(0)` recorre todos los procesos (con eso limpia
  el menú). Tiene `cd()`, `chdir()`, `getenv()`, `split()`, el `shell()` de `exec.dll` y la
  partida en red por LAN de `net.dll` (SDL_net por UDP; el programa toca sus paquetes con
  punteros, así que viven en un montón del intérprete con la forma de los de SDL_net). Se
  arranca como en el original, por línea de comandos: una máquina con
  `pixpang-fxi.exe "versiones\PiX Pang 2.1 (Fénix)\pixpang.dcb" servidor` juega y transmite, y
  otra con la IP de esa en vez de `servidor` ve su pantalla y maneja al jugador 2 (el servidor
  tiene que elegir 2 jugadores, y el puerto UDP 52000 tiene que estar abierto). Es el modo a
  medio hacer de la 2.1: el cliente ve los gráficos de los procesos del servidor, sin textos ni
  fondo. Logo, menú y marcadores dan iguales a su intérprete original.
- **2.1 y pre-2.1 (BennuGD 1.0)**: su `.dcb` (0x0710) numera como 0.93 y trae los nombres de
  las funciones del sistema que usa, que se buscan por nombre. A diferencia de 0.93 toda llamada
  es un proceso, `STRI2CHR` da un número, los tipos tienen otra numeración (8 trozos por tipo)
  y `save()` guarda todas las cadenas de un array. La 2.1 dibuja en 32 bits: FPG `f32`,
  imágenes con su alfa, solo el píxel 0 es transparente y cada píxel se mezcla con su alfa como
  la `libblit` que trae (que mezcla también los opacos: todo queda un nivel más oscuro, como en
  sus capturas). Copiar un gráfico de 32 bits a un mapa de otra profundidad no hace nada, igual
  que allá. La pre-2.1 pide la profundidad por defecto, 16 bits, y va por el camino de Fénix.
  Logo, menú y pantallas de juego dan iguales a sus intérpretes originales, salvo los fondos JPG
  (±1-2 niveles en algunos píxeles con el decodificador de stb_image; con la libjpeg 6b que
  usa ahora no se volvió a medir) y unos píxeles casi negros del logo de
  Fénix en la pre-2.1. Sin pantalla táctil (`mod_multi`) ni `exec()`.
- **`save()` de una lista de cadenas**: Fénix 0.84 guarda solo la primera (medido con el
  ejecutable original: el `records.dat` de la 1.5, 11 puntajes y 11 nombres, ocupa 48 bytes); el
  intérprete hace lo mismo, y BennuGD las guarda todas.
- `FXI_TRACE=1` en el entorno escribe cada llamada al sistema; `FXI_WATCH=PROCESO`, dónde está
  ese proceso en cada FRAME. `pixpang-fxi.exe juego.dcb --scan` lista sin correrlo lo que el
  intérprete trata aparte: funciones con FRAME (quien llama a una tendría que esperarla; sin
  hacer, porque ninguna versión las tiene), `CLONE` (tampoco) y listas de cadenas.

## Colores de 16 bits (agregado del port)

El original dibujaba en una pantalla de 16 bits (RGB565), así que los degradados se veían con
bandas. El port dibuja en 24 bits, pero en **Opciones** hay una fila más, **Colores de 16 bits**,
que calcula la pantalla en RGB565 como el original (también las mezclas translúcidas, con sus
tablas de alpha) y la muestra como la mostraba él (bits replicados: 231, 239, 247, 255, medido
en capturas del original). Con esa opción el menú y las pantallas fijas salen idénticas, pixel a
pixel, a capturas del original. Se guarda en `video.cfg`; `opciones.dat`
sigue con el formato del original. Solo cambia cómo se ve en esa máquina: en una partida online
cada uno elige el suyo.

## Online para dos (agregado del port)

No existe en el original: es un extra que no cambia nada del juego cuando no se usa.

- **Crear una partida**: en **Jugadores**, el control del jugador 2 tiene una opción más
  después del ayudante: **online** (la compu con flechas). Al tocar **JUGAR** aparece
  "Esperando al jugador 2", la partida queda publicada en la lista del servidor de partidas
  con tu apodo y el modo, y empieza sola cuando alguien entra.
- **Unirse**: en el menú principal, el botón **Online** (arriba a la izquierda) muestra las
  partidas abiertas (se actualiza cada 5 segundos), cada una con la bandera de quien la creó.
  Intro sobre una abre la tarjeta de ese jugador y otro Intro entra: el juego se pone al día con
  el del host en un momento y aparecés en su partida como jugador 2.
- **Mirar**: en esa misma lista aparecen las partidas en juego, "Ana vs Bob - Modo Aventura
  (mirar)", con la bandera de cada uno. Intro (y otro Intro en la tarjeta) entra a mirarla en
  vivo, un poco detrás de los jugadores; Esc sale, y cuando la partida termina se vuelve a la
  lista. Hasta 6 espectadores por partida.
- **Apodo**: arriba en esa misma pantalla, con tu bandera. Intro abre tu propia tarjeta y otro
  Intro lo cambia. Se guarda en `online.cfg` y es lo que ven los demás en la lista y en el
  marcador. El primero que usa un apodo se lo queda: si es de otro jugador, el juego avisa y
  vuelve al anterior.
- **Perfiles**: la tarjeta de un jugador (Intro sobre él en Partidas o Ranking) muestra su
  país, su mejor puntaje de cada modo (con el puesto si está en el ranking), cuántas partidas
  jugó (y cuántas online) y desde cuándo juega. Esc la cierra. Con izquierda o derecha pasa a
  sus **logros**, 12, que da el servidor y no se pierden: primera partida, 50 partidas, primera
  partida online, 20 online, los cinco jefes de la aventura (el fantasma, los marcianos, el
  gusano, Ultraball y, terminándola, Maskara: un jefe cuenta como vencido cuando la partida
  llegó al nivel siguiente), 100.000 y 1.000.000 de puntos, y haber sido el primero de algún
  ranking. Los que faltan se ven transparentes.
- **Por IP**: abajo en esa pantalla se puede escribir la IP de alguien en vez de usar la lista
  (para una LAN, o sin servidor; el host necesita el puerto TCP 7777 abierto).

Nadie reinicia el juego. Quien crea la partida es el jugador 1 y maneja los menús; el otro
juega con su teclado (flechas, Ctrl/espacio, Z) o su joystick, ve los textos en su idioma y
mantiene su ventana o pantalla completa. En la pantalla del invitado el marcador va invertido:
cada uno se ve a sí mismo a la izquierda (solo cambia el dibujo, la partida es la misma).

Cómo funciona: el juego anota desde que arranca todo lo que lo hace avanzar (semilla, reloj,
archivos guardados, las teclas de cada frame comprimidas, y lo que llega de afuera, como la
lista de partidas o el inicio y fin de cada sesión: unos KB) en un diario
(`src/engine/journal.hpp`). El que se une recibe el diario del host, vuelve su juego a cero
sin cerrarlo y lo re-ejecuta a toda velocidad (2500 frames tardan un cuarto de segundo),
verificando cada medio segundo de juego una huella del estado. Desde ese frame las dos
máquinas corren en *lockstep*: cada frame se pasan solo las teclas. El retraso de entrada se
calcula con el ping (2 o 3 frames en una LAN). Si las partidas dejaran de coincidir, la
conexión se corta con un aviso. El invitado no escribe nada en su disco mientras juega en la
partida de otro, así que cuando la sesión termina (el otro se fue, se cortó la conexión) vuelve
a su propio juego, con sus archivos, en la pantalla Online; el host sigue en el suyo.

Solo se conectan dos ejecutables compilados del mismo commit y con los mismos datos del juego.

Quién es cada jugador: la primera vez el juego anota en `online.cfg` una clave al azar
(`clave=`), que solo viaja al servidor de partidas y es lo que hace tuyo el apodo y tu perfil
(si cambiás de apodo, el perfil te sigue; copiando `online.cfg` a otra compu, también). El país
es la región configurada en Windows (en Linux, la de `LANG`); `pais=XX` en `online.cfg` (dos
letras, ISO 3166) lo cambia. Las banderas son las de famfamfam (dominio público) y los nombres
de los países, los de i18n-iso-countries (MIT), en los siete idiomas del juego
(`tools/make_flags.py`). Las dibuja el motor encima de la pantalla y no procesos del juego: la
bandera propia es de esa máquina y lo que hacen los procesos tiene que ser igual en las dos.

Para los espectadores, el host de una sesión creada con el servidor la deja listada ahí mientras
dura, y por cada espectador abre otra conexión por la que le manda su diario y después cada
frame (las teclas de los dos). La máquina del espectador lo reproduce como una repetición que
sigue llegando: se pone al día sin mostrar nada y después va a su ritmo, acelerando si se le
juntan frames. A los jugadores no les cambia nada: si un espectador se atrasa demasiado, se lo
corta a él.

### Repeticiones

Al terminar cualquier partida (online o no), al volver al título aparece **¿Guardar la
repetición? (S) Sí (N) No**. Es una pregunta de esa máquina: el juego no la ve, ni las teclas
que la contestan, y en una partida online cada uno contesta la suya; si nadie contesta se va
sola a los 30 segundos o al empezar otra partida. Las guardadas van a `rec/` (la carpeta que el
original creaba y nunca usó), unos 40 KB por partida corta.

En la pantalla **Online**, con izquierda y derecha se pasa a la sección **Repeticiones**: Intro
para verla, Supr dos veces para borrarla. Mientras se ve, Esc sale y mantener la flecha derecha
la pasa más rápido. Al terminar se vuelve a esa misma pantalla.

Una repetición es el diario de la partida desde que arrancó el juego, más el frame en que empezó
la partida: verla re-ejecuta todo desde el principio (lo anterior a la partida a toda velocidad,
sin verse ni oírse) y verifica la huella del estado en cada medio segundo; si otra versión del
juego la hace divergir, se corta con un aviso. Ver una reinicia el juego en el lugar (no se
cierra), y al terminar arranca una corrida nueva que va directo a la pantalla Online
(`--online=<sección>` en su línea de comandos).

### Ranking online

El original tenía uno a medio hacer (`enviarecords()` comentado en el game over). Acá cada
partida que termina va sola al ranking del servidor de partidas si el jugador de esa máquina
eligió un apodo y no usó trucos (el ayudante del menú no cuenta como truco): el juego primero
pregunta si el puntaje entra entre los 10 mejores de su modo y solo entonces manda la
repetición. Si entra, aparece "¡Entraste al ranking online! Puesto N". En una partida online
el host manda el del jugador 1 y el invitado el del 2. Hay ranking de Locura, Aventura y Safari
(el personalizado no, porque cada uno tiene sus pantallas).

Cada jugador está una sola vez por modo, con su mejor puntaje: uno mejor reemplaza al anterior
(y a su repetición), uno igual o peor no entra. Una partida que no sumó puntos (abrir una
guardada y salir) no va al ranking ni pregunta por la repetición.

En **Online → Ranking**, Intro sobre el modo lo cambia, e Intro sobre un puntaje abre la
tarjeta de ese jugador; otro Intro descarga la repetición y la muestra, y al terminar se vuelve
ahí. El servidor no puede re-ejecutar las
partidas (no tiene el juego), así que confía en lo que le mandan: la repetición queda a la vista
de todos.

### El servidor de partidas

`pixpang-server` (`src/tools/server.cpp`) guarda la lista de partidas abiertas y hace de puente
entre los dos jugadores: nadie abre puertos y nadie ve la IP de nadie. También guarda el ranking
en una carpeta (`index.tsv` y la repetición de cada puntaje, hasta 4 MB cada una; 30 puntajes en
total) y los jugadores (`players.tsv`: apodo, país, partidas, mejores puntajes y el SHA-256 de
su clave, nunca la clave), el segundo argumento: `pixpang-server [puerto] [carpeta]`, por
defecto `./ranking`. Al arrancar deja a cada jugador una vez por modo en el ranking; los puntajes
de antes de las claves son de su apodo hasta que alguien lo toma con su clave, y entonces pasan
a ser de ese jugador. Es un programa aparte, sin
SDL, que en cuanto empareja a dos solo pasa bytes de uno al otro. Está pensado para quedar
andando meses: cada conexión tiene tiempo límite en cada estado, la memoria por conexión está
acotada (si uno manda más rápido de lo que el otro lee, se le deja de leer y TCP lo frena) y hay
topes de conexiones por IP (16, un host con espectadores usa varias), de salas por IP (3) y en total (500). Se prueba con
`tools/server_stress.py` (clientes que hacen de todo, incluso portarse mal) y en cada cambio,
en GitHub Actions, se compila con g++ 14 sin warnings y se carga con AddressSanitizer +
LeakSanitizer (`.github/workflows/server.yml`).

En un VPS con Debian 13 (el repo es privado: `git clone` pide tu usuario y un token de GitHub
como contraseña; el servidor solo necesita `CMakeLists.txt`, `src/tools/server.cpp`, `src/engine/socket.*`,
`src/engine/bytes.hpp`, `src/engine/sha256.hpp` y `src/engine/input.hpp`):

```sh
sudo apt install g++ cmake git
git clone https://github.com/Tomattex/Pang-CPP.git && cd Pang-CPP
cmake -S . -B build-server -DPIXPANG_SERVER_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-server
sudo install -m 755 build-server/bin/pixpang-server /usr/local/bin/
```

Y para que arranque solo y se reinicie si algo pasa, `/etc/systemd/system/pixpang-server.service`:

```ini
[Unit]
Description=Servidor de partidas de PiX Pang
After=network-online.target
Wants=network-online.target

[Service]
ExecStart=/usr/local/bin/pixpang-server 7778 /var/lib/pixpang-server
StateDirectory=pixpang-server
DynamicUser=yes
Restart=always
RestartSec=2
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
MemoryMax=256M

[Install]
WantedBy=multi-user.target
```

```sh
sudo systemctl daemon-reload && sudo systemctl enable --now pixpang-server
journalctl -u pixpang-server -f     # salas, partidas y puntajes que entran al ranking
```

Hay que abrir el puerto TCP 7778 en el firewall del VPS (y en el del proveedor, si tiene uno).

El juego usa `pix-server.toms3.cc` (puerto 7778) salvo que `online.cfg` diga otro en
`servidor=<dirección>[:puerto]`; otro servidor por defecto se fija al compilar con
`-DPIXPANG_DEFAULT_SERVER=<dirección>`. Si el dominio está en Cloudflare, su registro tiene que
ser "DNS only" (nube gris): el proxy solo deja pasar HTTP.

Para pruebas automáticas: `--net host[:puerto]` espera jugadores desde que arranca (y de nuevo
después de cada sesión), `--net join:<ip o código de sala>` se une, `--net-server <servidor>` y
`--net-log archivo` (huellas del estado, para comparar las dos máquinas).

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
"impar = verdadero"...). También dibuja como él: la pantalla se arma en memoria con su blitter
(rotaciones y escalas con sus redondeos), su lista de objetos (los empates de `z` quedan como
en el original) y su redibujado por zonas (`restore_type`/`dump_type`). El botón Online del
menú queda fuera de esa lista y de esas zonas, para que el resto se dibuje igual que en el
original. Los fondos JPG se decodifican con la misma libjpeg 6b del IJG que traía el original
(`jpeg.dll`, vía SDL_image 1.2), así que salen con los mismos píxeles.

**Comprobado contra el ejecutable original** (2.0, con la opción de 16 bits): manejando el
`pixpang.exe` original con mensajes de teclado y capturando su ventana cada 100 ms, cada captura
es idéntica, píxel a píxel, a un cuadro del port (o a la mezcla de dos cuadros seguidos, cuando
la captura agarra la ventana a mitad de actualizarse) en un nivel de aventura entero con el
jugador quieto hasta que lo mata una bola, y en la entrada del primer jefe (el fantasma
escalándose con transparencia). Solo se separan donde decide el azar (la altura del salto al
morir, las bolas del jefe: la semilla del original sale de la hora) o el reloj real (el
parpadeo de "READY", que sigue a `timer[]`).

Estas diferencias son deliberadas:

- **`--window`** gana sobre `opciones.dat`; en el original la opción guardada la pisaba.
- **Textos en UTF-8**: `france.lng` y `portuguese.lng` están guardados en UTF-8 y el original
  mostraba sus tildes como dos caracteres raros ("PleinÃ©cran"). Acá se ven bien.
- **CD de audio**: no hay lectora, así que siempre se usa la banda sonora en OGG (lo mismo
  que hacía el original cuando no encontraba el CD).
- **Memoria**: cargar dos veces el mismo FPG o imagen reutiliza lo ya cargado. El original
  recargaba el fondo en cada nivel sin liberarlo nunca.
- **Bloques y escaleras** (`muneco1`/`muneco2`): en la 2.0 el jugador no podía bajar una
  escalera después de subirla del todo, temblaba 1 px parado sobre un bloque y atravesaba una
  pared si estaba parado sobre una plataforma. El port usa los arreglos de la 2.1 (un solo
  `collision()` de escaleras y +1 al apoyarse) y además frena contra las paredes que bajan
  hasta sus pies. Las escaleras de bloques se suben igual que antes. En el launcher,
  "2.0 (original)" conserva el comportamiento viejo.

## Licencias

El runtime reproduce comportamiento de Fénix 0.84 (GPL v2 o posterior): la fuente de
sistema (`src/engine/sysfont.inc`) y varios cálculos vienen de su código. El orden de
`qsort` viene de Wine (LGPL). Si se publica el port, tiene que ir bajo GPL.

Este programa se basa en parte en el trabajo del Independent JPEG Group (libjpeg 6b, para
los fondos JPG). Las banderas de la pantalla Online son las de famfamfam (dominio público) y
los nombres de los países, los de i18n-iso-countries (MIT).
