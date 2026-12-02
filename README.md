<p align="center">
  <img src="icono/dapson_256.png" width="200" alt="Dapson Chess Compiler">
</p>

# Dapson

Compilador e intérprete de **Dapson**, un lenguaje en español hecho con Flex, Bison y C.

## Requisitos

```
sudo apt install gcc flex bison make
```

## Compilar

```
make
```

Esto crea el ejecutable `dapson` en la raíz del proyecto. Para borrar lo compilado: `make clean`.

## Usar

```
./dapson archivo.dap       # ejecuta el programa
./dapson -d archivo.dap    # además muestra el AST y la tabla de símbolos
./dapson --blender salida.py archivo.dap   # además genera el script de Blender con la partida
./dapson --vivo 10.0.2.2:5005 archivo.dap  # envia cada jugada a Blender en vivo
./dapson --reiniciar 10.0.2.2:5005   # deja el tablero de Blender en su posicion inicial
./dapson --jugar           # dos personas juegan escribiendo las jugadas
```

## Comandos de ejemplo

| Comando | Qué hace |
|---|---|
| `make debug` | Corre el ejemplo 1 mostrando el AST y la tabla de símbolos |
| `make ajedrez` | Una partida de ajedrez de ejemplo |
| `make errores-ajedrez` | Una jugada ilegal a propósito |
| `make ejemplos` | Corre los 11 ejemplos de ajedrez |
| `make blender` | Genera el script de Blender de cada ejemplo en `salida/` |
| `make jugar` | Modo de dos jugadores, guarda `salida/partida.py` |

## Reglas del lenguaje

| Qué | Cómo se escribe |
|---|---|
| Variable | `sea nombre: tipo = valor;` |
| Constante | `fijo nombre: tipo = valor;` |
| Asignación | `nombre = valor;` |
| Imprimir | `imprimir expresion;` |
| Tipos | `entero` `decimal` `texto` `caracter` `booleano` |
| Función | `funcion nombre(a: tipo, b: tipo): tipo { ... }` |
| Retornar | `retornar expresion;` |
| Función sin valor | `funcion nombre() { ... }` (o `: nada`) |
| Condicional | `si condicion: { ... } sino { ... }` |
| Comparaciones | `==` `!=` `>` `<` `>=` `<=` (también `es`, `no es`, `mayor`, `menor`) |
| O lógico | `\|\|` (o `o`) |
| Tipo arreglo | `entero[]` `decimal[]` `texto[]` `caracter[]` `booleano[]` |
| Arreglo literal | `[10, 20, 30]` o vacío `[]` |
| Leer elemento | `lista[i]` (la primera posición es 0) |
| Agregar al final | `lista.agregar(x);` |
| Quitar el último | `lista.quitar()` (devuelve el elemento) |
| Cantidad | `lista.largo()` |
| Mover una pieza | `mover peon_b5 hacia e4;` |
| Coronar un peón | `mover peon_b5 hacia e8 como reina;` |

## Ajedrez

Las piezas blancas terminan en `_b` y las negras en `_n`. Las blancas siempre empiezan.

| Pieza | Nombres |
|---|---|
| Peones | `peon_b1` … `peon_b8`, `peon_n1` … `peon_n8` |
| Torres | `torre_b1`, `torre_b2`, `torre_n1`, `torre_n2` |
| Caballos | `caballo_b1`, `caballo_b2`, `caballo_n1`, `caballo_n2` |
| Alfiles | `alfil_b1`, `alfil_b2`, `alfil_n1`, `alfil_n2` |
| Reinas | `reina_b`, `reina_n` |
| Reyes | `rey_b`, `rey_n` |

Las casillas van de `a1` a `h8`. Los nombres de las piezas, las casillas y las palabras `mover`, `hacia` y `como` no se pueden usar como nombres de variable.

Cada `mover` se valida al ejecutar con las reglas del ajedrez: que la pieza siga viva, que sea su turno, que el movimiento sea el de esa pieza, que no haya piezas en el camino, que no caiga sobre una pieza propia y que el propio rey no quede en jaque. Una jugada ilegal detiene el programa con un error.

Incluye el enroque (se mueve el rey 2 casillas), la captura al paso y la coronación del peón: `como reina`, `como torre`, `como alfil` o `como caballo` (si no se escribe, corona a reina). Una pieza conserva su nombre aunque corone: después de coronar, `peon_b5` se mueve como la pieza nueva.

La partida termina sola con jaque mate o con tablas (ahogado, material insuficiente, la misma posición 3 veces o 50 jugadas sin captura ni movimiento de peón). Cuando termina ya no se puede mover.

## Ejemplos de ajedrez

Los 11 ejemplos están en `examples/ejemplo_01_...` hasta `examples/ejemplo_11_...`:
mate del pastor, apertura italiana, gambito de dama, defensa siciliana, mate del loco, caballos, captura de peones, torres, apertura española, defensa francesa y coronación de un peón.

## Blender

Dapson puede convertir una partida en una animación de Blender:

```
./dapson --blender salida/partida.py examples/ejemplo_01_mate_pastor.dap
```

1. Abrir `ajedrez.blend` en Blender.
2. Ir a la pestaña **Scripting**, abrir el `.py` generado y darle **Run Script**.
3. Darle play a la línea de tiempo.

El script borra la animación anterior de las piezas y anima la partida: cada pieza se levanta y se mueve (el caballo salta más alto), y las piezas capturadas salen al cajón de su color, el peón que corona se guarda y aparece la pieza nueva, y la casilla del rey en jaque se marca en rojo. Los nombres de las piezas del script (`Peon_B_e2`, `Caballo_N_g8`, ...) son los mismos de la escena.

## Blender en vivo

Para ver la partida moverse en Blender mientras Dapson valida cada jugada:

1. Abrir `ajedrez.blend` en Blender, ir a **Scripting**, abrir `blender/receptor.py` y darle **Run Script** (una sola vez). Queda escuchando en el puerto 5005.
2. En la terminal del compilador:

```
./dapson --vivo 10.0.2.2:5005 examples/ejemplo_01_mate_pastor.dap
./dapson --jugar --vivo 10.0.2.2:5005
```

`10.0.2.2` es la dirección de Windows vista desde la máquina virtual de VirtualBox (red NAT). Si el compilador y Blender corren en la misma máquina se usa `localhost:5005`. Si Windows pregunta por el firewall, permitir Blender en redes privadas.

## Dos jugadores

```
./dapson --jugar
```

Las blancas y las negras escriben sus jugadas por turnos, por ejemplo `peon_b5 e4`. Para coronar se agrega la pieza (`peon_b5 e8 reina`) y para enrocar se mueve el rey 2 casillas (`rey_b g1`). Cada jugada se valida con las reglas del ajedrez de Dapson y la partida termina con jaque mate o tablas. Comandos: `tablero`, `ayuda`, `salir`. Al salir se guarda `partida.py` (o el archivo de `--blender`) para animarla en Blender.

## Carpetas

```
include/        encabezados públicos (.h)
src/ast/        árbol sintáctico
src/chess/      tablero, reglas del ajedrez y modo de dos jugadores
src/blender/    generador del script de Blender
src/lexer/      análisis léxico (Flex)
src/parser/     análisis sintáctico (Bison)
src/semantic/   análisis semántico
src/runtime/    ejecución
examples/       los 11 ejemplos de ajedrez y una jugada ilegal a propósito
blender/        receptor.py, el script de Blender para el modo en vivo
icono/          el logo y el instalador del icono de los archivos .dap
```