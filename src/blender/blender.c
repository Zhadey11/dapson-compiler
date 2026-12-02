#include "blender.h"
#include "chess.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static FILE *out = NULL;
static int moves_written = 0;
static int live_socket = -1; /* conexion con el receptor de Blender (modo --vivo) */

/* Manda una linea al receptor de Blender */
static void live_send(const char *text) {
  if (live_socket >= 0) {
    size_t length = strlen(text);
    if (write(live_socket, text, length) < 0) {
      close(live_socket);
      live_socket = -1;
    }
  }
}

/* Lo que va al inicio del script: ayudas para mover las piezas en Blender */
static const char *HEADER =
    "# Script generado por el compilador Dapson (--blender).\n"
    "# Abrir ajedrez.blend en Blender, ir a Scripting, abrir este archivo y darle Run Script.\n"
    "# Borra la animacion anterior de las piezas y anima la partida de este archivo.\n"
    "import bpy\n"
    "from math import radians\n"
    "from mathutils import Vector\n"
    "\n"
    "PREFIJOS = ('Peon_', 'Torre_', 'Caballo_', 'Alfil_', 'Dama_', 'Rey_')\n"
    "escena = bpy.context.scene\n"
    "\n"
    "def pieza(nombre):\n"
    "    return bpy.data.objects[nombre]\n"
    "\n"
    "# 1. Se guarda la posicion inicial de cada pieza (frame 1) y se borra la animacion vieja\n"
    "escena.frame_set(1)\n"
    "piezas = [o for o in bpy.data.objects if o.name.startswith(PREFIJOS)]\n"
    "cajones = {'B': pieza('Cajon-blancas'), 'N': pieza('Cajon-Negras')}\n"
    "estado = {}      # donde esta cada pieza ahora\n"
    "giro = {}        # su rotacion inicial\n"
    "cerrado = {}     # donde esta cada cajon cerrado\n"
    "for o in piezas:\n"
    "    estado[o.name] = o.location.copy()\n"
    "    giro[o.name] = o.rotation_euler.copy()\n"
    "for letra, cajon in cajones.items():\n"
    "    cerrado[letra] = cajon.location.copy()\n"
    "for o in piezas + list(cajones.values()):\n"
    "    o.animation_data_clear()\n"
    "for o in piezas:\n"
    "    o.location = estado[o.name]\n"
    "    o.rotation_euler = giro[o.name]\n"
    "    o.scale = (1, 1, 1)\n"
    "for letra, cajon in cajones.items():\n"
    "    cajon.location = cerrado[letra]\n"
    "\n"
    "# 2. La rejilla del tablero se calcula con los peones: a2 -> h2 son 7 columnas, a2 -> a7 son 5 filas\n"
    "a2 = estado['Peon_B_a2']\n"
    "PASO_COL = (estado['Peon_B_h2'] - a2) / 7\n"
    "PASO_FIL = (estado['Peon_N_a7'] - a2) / 5\n"
    "\n"
    "def centro(casilla):\n"
    "    col = 'abcdefgh'.index(casilla[0])\n"
    "    fil = int(casilla[1])\n"
    "    return a2 + PASO_COL * col + PASO_FIL * (fil - 2)\n"
    "\n"
    "frame = 1                       # frame donde empieza lo siguiente\n"
    "cajon_abierto = {'B': False, 'N': False}\n"
    "guardadas = {'B': 0, 'N': 0}    # piezas ya guardadas en cada cajon\n"
    "SALE_CAJON = 5.5                # cuanto se abre el cajon\n"
    "\n"
    "def clave(obj, f, pos, rot=None):\n"
    "    obj.location = pos\n"
    "    obj.keyframe_insert(data_path='location', frame=f)\n"
    "    if rot is not None:\n"
    "        obj.rotation_euler = rot\n"
    "        obj.keyframe_insert(data_path='rotation_euler', frame=f)\n"
    "\n"
    "def abrir_cajon(letra):\n"
    "    global frame\n"
    "    if cajon_abierto[letra]:\n"
    "        return\n"
    "    cajon = cajones[letra]\n"
    "    lado = -1 if letra == 'B' else 1          # las blancas estan en y negativo\n"
    "    clave(cajon, frame, cerrado[letra])\n"
    "    clave(cajon, frame + 20, cerrado[letra] + Vector((0, lado * SALE_CAJON, 0)))\n"
    "    cajon_abierto[letra] = True\n"
    "    frame += 20\n"
    "\n"
    "def cerrar_cajones():\n"
    "    global frame\n"
    "    for letra, cajon in cajones.items():\n"
    "        if cajon_abierto[letra]:\n"
    "            clave(cajon, frame, cajon.location.copy())\n"
    "            clave(cajon, frame + 20, cerrado[letra])\n"
    "    frame += 20\n"
    "\n"
    "def guardar(nombre):\n"
    "    \"\"\"La pieza capturada sale volando al cajon de su color y se acuesta.\"\"\"\n"
    "    global frame\n"
    "    letra = nombre.split('_')[1]\n"
    "    abrir_cajon(letra)\n"
    "    obj = pieza(nombre)\n"
    "    lado = -1 if letra == 'B' else 1\n"
    "    n = guardadas[letra]\n"
    "    guardadas[letra] += 1\n"
    "    pos = estado[nombre]\n"
    "    destino = Vector((-7.0 + 2.0 * (n % 8), lado * (11.5 + 2.0 * (n // 8)), 0.8))\n"
    "    arriba = pos + Vector((0, 0, 4.5))\n"
    "    rot0 = obj.rotation_euler.copy()\n"
    "    rot1 = rot0.copy()\n"
    "    rot1.x = radians(-90)\n"
    "    clave(obj, frame, pos, rot0)\n"
    "    clave(obj, frame + 15, arriba, rot0)\n"
    "    clave(obj, frame + 30, destino + Vector((0, 0, 4.5)), rot1)\n"
    "    clave(obj, frame + 40, destino, rot1)\n"
    "    estado[nombre] = destino\n"
    "    frame += 40\n"
    "\n"
    "def mover(nombre, de, a, captura=None, salto=1.0):\n"
    "    global frame\n"
    "    if captura:\n"
    "        guardar(captura)\n"
    "    obj = pieza(nombre)\n"
    "    inicio = estado[nombre]\n"
    "    destino = inicio + (centro(a) - centro(de))\n"
    "    casillas = max(abs(ord(a[0]) - ord(de[0])), abs(int(a[1]) - int(de[1])))\n"
    "    pasos = 4 + 2 * casillas                  # cada paso son 5 frames\n"
    "    rot = obj.rotation_euler.copy()\n"
    "    for i in range(pasos + 1):\n"
    "        t = i / pasos\n"
    "        pos = inicio.lerp(destino, t)\n"
    "        pos.z = inicio.z + 4 * salto * t * (1 - t)   # el salto en parabola\n"
    "        clave(obj, frame + 5 * i, pos, rot)\n"
    "    estado[nombre] = destino\n"
    "    frame += 5 * pasos + 10\n"
    "\n"
    "# ---- La partida ----\n";

/* Nombre del objeto de Blender de una pieza: Peon_B_e2, Dama_N_d8, ... */
static void blender_name(int piece, char *buf, size_t size) {
  static ChessBoard start;
  static int ready = 0;
  if (!ready) {
    chess_board_init(&start);
    ready = 1;
  }
  const char *kind = "";
  switch (chess_piece_kind(piece)) {
    case KIND_PEON: kind = "Peon"; break;
    case KIND_TORRE: kind = "Torre"; break;
    case KIND_CABALLO: kind = "Caballo"; break;
    case KIND_ALFIL: kind = "Alfil"; break;
    case KIND_REINA: kind = "Dama"; break;
    case KIND_REY: kind = "Rey"; break;
  }
  char square[3];
  chess_square_name(start.square_of[piece], square);
  snprintf(buf, size, "%s_%c_%s", kind, chess_piece_is_white(piece) ? 'B' : 'N',
           square);
}

int blender_open(const char *path) {
  out = fopen(path, "w");
  if (out == NULL) {
    return 0;
  }
  fputs(HEADER, out);
  return 1;
}

int blender_connect(const char *host_port) {
  char host[64];
  const char *colon = strrchr(host_port, ':');
  if (colon == NULL || colon == host_port || (size_t)(colon - host_port) >= sizeof(host)) {
    fprintf(stderr, "Direccion invalida '%s' (use por ejemplo 10.0.2.2:5005)\n", host_port);
    return 0;
  }
  memcpy(host, host_port, (size_t)(colon - host_port));
  host[colon - host_port] = '\0';
  if (strcmp(host, "localhost") == 0) {
    strcpy(host, "127.0.0.1");
  }

  struct sockaddr_in address;
  memset(&address, 0, sizeof(address));
  address.sin_family = AF_INET;
  address.sin_port = htons((unsigned short)atoi(colon + 1));
  if (inet_pton(AF_INET, host, &address.sin_addr) != 1) {
    fprintf(stderr, "Direccion invalida '%s'\n", host);
    return 0;
  }

  live_socket = socket(AF_INET, SOCK_STREAM, 0);
  if (live_socket < 0 ||
      connect(live_socket, (struct sockaddr *)&address, sizeof(address)) < 0) {
    perror("No se pudo conectar con Blender (esta corriendo receptor.py?)");
    if (live_socket >= 0) {
      close(live_socket);
    }
    live_socket = -1;
    return 0;
  }
  live_send("NUEVA\n");
  return 1;
}


void blender_record_move(int piece, int from, int to, int captured) {
  if (out == NULL && live_socket < 0) {
    return;
  }
  char name[32];
  char from_name[3];
  char to_name[3];
  /* el caballo salta mas alto (4.0) que las demas piezas (1.0) */
  const char *jump = chess_piece_kind(piece) == KIND_CABALLO ? ", salto=4.0" : "";
  blender_name(piece, name, sizeof(name));
  chess_square_name(from, from_name);
  chess_square_name(to, to_name);

  char line[160];
  if (captured >= 0) {
    char captured_name[32];
    blender_name(captured, captured_name, sizeof(captured_name));
    snprintf(line, sizeof(line), "MOVE %s %s %s %s %s\n", name, from_name, to_name,
             jump[0] ? "4.0" : "1.0", captured_name);
  } else {
    snprintf(line, sizeof(line), "MOVE %s %s %s %s\n", name, from_name, to_name,
             jump[0] ? "4.0" : "1.0");
  }
  live_send(line);
  if (out == NULL) {
    moves_written++;
    return;
  }
  if (captured >= 0) {
    char captured_name[32];
    blender_name(captured, captured_name, sizeof(captured_name));
    fprintf(out, "mover('%s', '%s', '%s', captura='%s'%s)\n", name, from_name,
            to_name, captured_name, jump);
  } else {
    fprintf(out, "mover('%s', '%s', '%s'%s)\n", name, from_name, to_name, jump);
  }
  moves_written++;
}

void blender_close(void) {
  if (live_socket >= 0) {
    live_send("FIN\n");
    close(live_socket);
    live_socket = -1;
  }
  if (out == NULL) {
    return;
  }
  fprintf(out, "\ncerrar_cajones()\n");
  fprintf(out, "escena.frame_start = 1\n");
  fprintf(out, "escena.frame_end = frame\n");
  fprintf(out, "escena.frame_set(1)\n");
  fprintf(out, "print('Dapson: %d jugada(s) animadas')\n", moves_written);
  fclose(out);
  out = NULL;
}