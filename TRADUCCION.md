# Guía para traducir los procesos de Fénix a C++

El juego se traduce **literalmente**, proceso por proceso, sobre el runtime de `src/engine/`.
La meta es que se juegue *exactamente* igual que el original, así que se respetan también
los bugs, las rarezas de tiempo (`Frame` de más o de menos) y el orden de las operaciones.
No se refactoriza ni se "arregla" nada; si algo parece un bug del original, se traduce igual
y se deja un comentario `// (original)` explicándolo. La única excepción, pedida a propósito,
es el choque del jugador con bloques y escaleras en `muneco1`/`muneco2`, marcado
`// (arreglo)` (ver "Diferencias con el original" en el README).

## Archivos

| Archivo | Qué es | ¿Se edita a mano? |
|---|---|---|
| `src/game/globals.hpp` | Todas las `GLOBAL` y `LOCAL` del juego, y los structs (`ops`, `pantalla`...) | No (avisar si falta algo) |
| `src/game/procs.hpp` | Un `struct` por `PROCESS`, con sus parámetros como miembros y su constructor. Lo genera `tools/gen_procs.py` | No |
| `src/game/game.hpp` | Incluye todo lo anterior + `P(id)`, `arg(n)`, `odd(v)` | No |
| `src/game/*.cpp` | El cuerpo (`run()`) de cada proceso | **Sí** |

Cada `.cpp` empieza con `#include "game/game.hpp"` y define `fx::Task Nombre::run() { ... }`
para cada proceso que le toca, en el mismo orden que el original. El nombre del `struct` es
el del proceso con la primera letra en mayúscula (`bola` → `Bola`, `int3_cuadro1` →
`Int3_cuadro1`). En `procs.hpp`, encima de cada `struct`, figura el archivo y la línea del
original, y el `.cpp` donde va su cuerpo.

Para comprobar que un archivo compila (sin enlazar; se puede usar mientras otros compilan):

```bat
port\tools\compile.bat src\game\intres.cpp
```

## Variables

- **Parámetros** del proceso: ya son miembros del `struct` (o los locales predefinidos `x`,
  `y`, `graph`... de la clase base). Se usan por su nombre.
- **`PRIVATE`**: variables locales al principio de `run()`, **siempre inicializadas**
  (en Fénix valen 0 / `""` por defecto): `int anim = 0; int parpadeas = 120;`.
- **Tipos**: sin tipo o `int` → `int`; `byte` → `uint8_t` (da la vuelta en 256, como en
  Fénix); `word` → `uint16_t`; `string` → `std::string`.
- **Arrays**: en Fénix `int a[N]` tiene **N+1** elementos → `int a[N + 1] = {};`.
- **Struct privado `partidaguardada`**: `PartidaGuardada partidaguardada;` (ya está declarado
  en `globals.hpp`).
- **`LOCAL`** (`bugazo`, `ancho`, `alto`) y locales predefinidos (`x`, `y`, `z`, `graph`,
  `file`, `angle`, `size`, `size_x`, `size_y`, `flags`, `alpha`, `region`, `ctype`,
  `resolution`, `priority`, `father`, `son`, `bigbro`): miembros heredados, se usan directo.
- **`id`** (el propio) → `id()`. `id.alto` → `alto`.
- **Locales de otro proceso** (`father.x`, `toca.y`, `id_bolas[n].x`, `escaleras.graph`) →
  `P(father).x`, `P(toca).y`, `P(id_bolas[n]).x`, `P(escaleras).graph`. Funciona para leer y
  escribir. Si el proceso ya no existe, `P()` devuelve un objeto descartable (no se cuelga).
- Si una variable privada se llama igual que algo del runtime (`time`, `len`, `key`...),
  se renombra con un `_` al final y se comenta.

## Sentencias

| Fénix | C++ |
|---|---|
| `Frame;` | `co_await frame();` |
| `Frame(n);` | `co_await frame(n);` |
| `Return;` (en cualquier parte) | `co_return;` |
| `Loop ... End` | `for (;;) { ... }` |
| `While(c) ... End` | `while (c) { ... }` |
| `Repeat ... Until(c)` | `do { ... } while (!(c));` |
| `From i=a To b; ... End` | `for (i = a; i <= b; i++)` (si `a > b` y no hay `Step`, el paso es `-1` y la condición `i >= b`) |
| `From i=a To b Step s; ... End` | `for (i = a; s > 0 ? i <= b : i >= b; i += s)` (escribirlo con el signo ya resuelto) |
| `For(a; c; b) ... End` | `for (a; c; b) { ... }` |
| `If(c) ... Elseif(d) ... Else ... End` | `if (c) { ... } else if (d) { ... } else { ... }` |
| `If c: ... End` (sintaxis con `:`) | `if (c) { ... }` |
| `Switch(v) Case 1,2: ... End Case 3..5: ... End Default: ... End End` | **cadena de `if / else if`** (`v == 1 \|\| v == 2`, `v >= 3 && v <= 5`). No usar `switch`: en Fénix un `Break` dentro de un `Case` sale del **bucle** que lo contiene, en C++ saldría del `switch`. |
| `Break;` / `Continue;` | `break;` / `continue;` |

Un `If` sin `End` no existe: hay que fijarse bien dónde cierra cada bloque (la indentación
del original muchas veces miente).

## Expresiones: ¡cuidado con la lógica de Fénix!

Fénix 0.84 hereda la lógica de DIV, que **no es la de C**:

1. **Una condición es verdadera si el valor es impar** (se mira el bit 0). Las comparaciones
   dan 0/1 y los ids de proceso son siempre impares, así que casi siempre da igual. Pero si
   se usa un número cualquiera como condición (`If(bolas)`, `While(contador)`), hay que
   escribir `if (odd(bolas))`.
2. **`AND`, `OR`, `XOR` (y `&&`, `||`, `|`, `^`) son operaciones de bits**, sin
   cortocircuito: **los dos lados se evalúan siempre**.
3. **`NOT` / `!` es `~x`** (complemento a uno). Con 0/1 o ids equivale al `!` de C++; con
   otros números no (`!2` es verdadero en Fénix): ahí, `odd(~v)`.
4. **`AND`, `OR` y `XOR` tienen la misma precedencia y asocian a la derecha**:
   `a AND b OR c` es `a AND (b OR c)`. Las comparaciones van antes. Al traducir, poner los
   paréntesis que reflejen esto.

Cómo traducir en la práctica:

- Condiciones hechas de comparaciones y funciones que dan 0/1 o un id (`key()`, `exists()`,
  `file_exists()`, `mouse.left`, `collision()`, `is_playing_song()`...): usar `&&`, `||` y
  `!` normales, con los paréntesis del punto 4.
- **Excepción**: si el operando de la **derecha** de un `AND`/`OR` tiene efectos
  (`collision()`, `get_id()`, `rand()`, llamar a un proceso, `signal()`...), en Fénix se
  ejecuta siempre. Ahí usar `&` / `|` con operandos booleanos para que no haya cortocircuito:
  `if ((x > 3) & (collision<Bloques>() != 0))`. Ojo con `collision()`: cada llamada avanza al
  siguiente proceso que choca.
- Números cualesquiera combinados con `AND`/`OR`: `&`/`|` tal cual, y `odd()` para la verdad.

Otros detalles:

- `=>` y `=<` son `>=` y `<=`; `<>` es `!=`.
- Asignación dentro de una condición: `If(toca=collision(Type bloques))` →
  `if ((toca = collision<Bloques>()))`.
- División entera: igual que en C++.
- Concatenar texto y números: Fénix convierte solo (`".\tour\"+num+".pang"`); en C++ usar
  `itoa()`: `"./tour/" + itoa(num) + ".pang"`. Cuidado con `"a" + "b"` entre literales: en
  C++ no compila; usar `std::string("a") + "b"`.
- Las cadenas del código van en UTF-8 tal cual (`"¡Hola!"`).
- **Rutas**: cambiar `\` por `/` (en Fénix la `\` no es escape, en C++ sí):
  `".\fpg\pixpang.fpg"` → `"./fpg/pixpang.fpg"`, `"c:\PiXPang\"+entry` → `"c:/PiXPang/" + entry`.

## Procesos

| Fénix | C++ |
|---|---|
| `bola(400,100,4,0);` | `spawn<Bola>(400, 100, 4, 0);` |
| `id_x = muneco1();` | `id_x = spawn<Muneco1>();` |
| `collision(Type bloques)` | `collision<Bloques>()` (devuelve el id o 0) |
| `collision(id)` | `collision(id)` (devuelve 1 o 0) |
| `get_id(Type x)` | `get_id<X>()` |
| `exists(Type x)` / `exists(id)` | `exists<X>()` / `exists(id)` |
| `signal(Type x, s_kill)` | `signal<X>(s_kill);` |
| `signal(id, s_kill_tree)` | `signal(id, s_kill_tree);` |
| `let_me_alone();` | `let_me_alone();` |

Al llamar a un proceso, este corre en el acto hasta su primer `Frame` (igual que en Fénix).
Si un proceso se mata a sí mismo o lo matan mientras corre, el runtime lo detiene solo:
no hay que hacer nada especial.

## Funciones de Fénix disponibles

Están en el namespace `fx` (ya hay `using namespace fx;`). Mismos nombres, en minúscula:

- **Texto**: `write(f,x,y,al,txt)`, `write_int(f,x,y,al,&var)`, `write_string(f,x,y,al,&str)`,
  `delete_text(id)` (`all_text` = 0), `move_text`, `set_text_color(c)`, `text_width(f,s)`,
  `text_height(f,s)`, `write_in_map(f,txt,al)`, `text_z`.
  `OFFSET var` → `&var`. **Si `var` es una `PRIVATE`** (o un parámetro) del proceso, pasar
  además `id()` como dueño: `write_int(fnt1, 0, 0, 0, &cont_bloque, id())`; así el texto no
  lee memoria liberada cuando el proceso muere.
- **Gráficos**: `load_fpg`, `unload_fpg`, `load_png`, `load_image`, `new_map(w,h,depth)`,
  `unload_map(file,graph)`, `graphic_info(file,graph,g_wide/g_height/g_x_center/g_y_center)`,
  `map_get_pixel`, `map_put_pixel`, `map_put`, `map_block_copy`, `put_screen`,
  `clear_screen`, `xput`, `get_screen()`, `save_png(file,graph,ruta)`, `define_region`,
  `drawing_map`, `drawing_color`, `draw_fcircle`, `rgb(r,g,b)`.
- **Scroll**: `start_scroll(n,file,graph,back,region,flags)`, `stop_scroll(n)`,
  `scroll[0].camera = id();` (en Fénix `scroll.camera` es `scroll[0]`), `ctype = c_scroll;`.
- **Fuentes**: `load_fnt`, `unload_fnt`.
- **Sonido**: `load_wav`, `play_wav(s,loops)` (devuelve canal), `set_panning(canal,izq,der)`,
  `load_song`, `play_song(id,loops)`, `stop_song`, `unload_song`, `is_playing_song`,
  `fade_music_off(ms)`, `play_cd`, `stop_cd`, `is_playing_cd` (siempre 0: no hay CD).
- **Entrada**: `key(_esc)` (todas las constantes `_a`, `_enter`, `_up`... en minúscula),
  `scan_code`, `ascii`, `mouse.x/y/left/right/middle/graph/file/z...`,
  `get_joy_position(eje)`, `get_joy_button(n)`, `select_joy`.
- **Tiempo y ventana**: `timer[n]`, `set_fps`, `set_mode(m800x600)`, `set_title`,
  `set_icon`, `full_screen`, `fps`, `time()`, `ftime(fmt,t)`, `fx::exit(0, 0)` /
  `fx::exit("texto", 0)` (escribir siempre `fx::exit` para no chocar con el de C).
  `dump_type`, `restore_type`, `graph_mode`, `alpha_steps`, `sound_freq`, `sound_mode`
  existen pero no hacen nada (se asignan igual que en el original).
- **Matemática**: `rand(a,b)`, `rand_seed`, `get_dist(id)`, `get_angle(id)`,
  `fget_dist`, `fget_angle`, `get_distx(ang,d)`, `get_disty(ang,d)`, `advance(n)`.
- **Cadenas**: `itoa`, `atoi`, `substr(s,inicio,cant)`, `chr(n)`, `len(s)`.
- **Archivos**: `file_exists`, `load(ruta, var)`, `save(ruta, var)` (con `ops`, `pantalla`,
  `partidaguardada`, `mundo_alcanzado`...), `fopen(ruta, O_READ)`, `fgets(h)`, `fclose(h)`,
  `glob(patrón)` + `fileinfo.name`, `mkdir`.
- **Depuración**: `say(txt)`.
- `argv[n]` → `arg(n)` (devuelve `""` si no existe).

Si falta alguna función del runtime, **no edites `src/engine/`**: escribí un stub `static` en
un `namespace { }` al principio de tu `.cpp`, marcado `// TODO(motor): ...`, y avisalo en el
informe final.

## Ejemplo

```
Process cachodisp(x,y,graph);
Begin
	region=2;
	Frame;
End

Process escaleras(x,y);
Private
	anim;
	toca;
Begin
	graph=429;
	Loop
		If(father.x>x AND anim<3) anim++; End
		If(toca=collision(Type bloques)) toca.y-=1; End
		Frame(200);
	End
End
```

```cpp
fx::Task Cachodisp::run() {
    region = 2;
    co_await frame();
}

fx::Task Escaleras::run() {
    int anim = 0;
    int toca = 0;
    graph = 429;
    for (;;) {
        if (P(father).x > x && anim < 3) anim++;
        if ((toca = collision<Bloques>())) P(toca).y -= 1;
        co_await frame(200);
    }
}
```

Se conservan los comentarios del original (en castellano) junto al código que comentan. El
código comentado del original (`// bola(...)`) también se conserva, como comentario.
