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
    "import re\n"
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
    "# 1. Se borran las piezas coronadas y la marca de jaque de una corrida anterior\n"
    "for o in list(bpy.data.objects):\n"
    "    if o.name == 'Jaque_marca' or re.fullmatch(r'(Dama|Torre|Caballo|Alfil)_[BN]_p[a-h]', o.name):\n"
    "        bpy.data.objects.remove(o, do_unlink=True)\n"
    "\n"
    "# 2. Se guarda la posicion inicial de cada pieza (frame 1) y se borra la animacion vieja\n"
    "escena.frame_set(1)\n"
    "piezas = [o for o in bpy.data.objects if o.name.startswith(PREFIJOS)]\n"
    "cajones = {'B': pieza('Cajon-blancas'), 'N': pieza('Cajon-Negras')}\n"
    "estado = {}      # donde esta cada pieza ahora\n"
    "giro = {}        # su rotacion inicial\n"
    "altura = {}      # su altura inicial\n"
    "cerrado = {}     # donde esta cada cajon cerrado\n"
    "for o in piezas:\n"
    "    estado[o.name] = o.location.copy()\n"
    "    giro[o.name] = o.rotation_euler.copy()\n"
    "    altura[o.name] = o.location.z\n"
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
    "# 3. La rejilla del tablero se calcula con los peones: a2 -> h2 son 7 columnas, a2 -> a7 son 5 filas\n"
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
    "dentro = {'B': [], 'N': []}     # piezas guardadas en cada cajon\n"
    "SALE_CAJON = 5.5                # cuanto se abre el cajon\n"
    "# pieza de la que se copia el modelo cuando un peon corona\n"
    "MOLDES = {('Dama', 'B'): 'Dama_B_d1', ('Dama', 'N'): 'Dama_N_d8',\n"
    "          ('Torre', 'B'): 'Torre_B_a1', ('Torre', 'N'): 'Torre_N_a8',\n"
    "          ('Caballo', 'B'): 'Caballo_B_b1', ('Caballo', 'N'): 'Caballo_N_b8',\n"
    "          ('Alfil', 'B'): 'Alfil_B_c1', ('Alfil', 'N'): 'Alfil_N_c8'}\n"
    "\n"
    "def clave(obj, f, pos, rot=None):\n"
    "    obj.location = pos\n"
    "    obj.keyframe_insert(data_path='location', frame=f)\n"
    "    if rot is not None:\n"
    "        obj.rotation_euler = rot\n"
    "        obj.keyframe_insert(data_path='rotation_euler', frame=f)\n"
    "\n"
    "def clave_escala(obj, f, valor):\n"
    "    obj.scale = (valor, valor, valor)\n"
    "    obj.keyframe_insert(data_path='scale', frame=f)\n"
    "\n"
    "# La marca roja del jaque: un cuadro rojo que se mueve a la casilla del rey\n"
    "malla = bpy.data.meshes.new('Jaque_marca')\n"
    "malla.from_pydata([(-0.9, -0.9, 0), (0.9, -0.9, 0), (0.9, 0.9, 0), (-0.9, 0.9, 0)], [], [(0, 1, 2, 3)])\n"
    "rojo = bpy.data.materials.new('Jaque_rojo')\n"
    "rojo.diffuse_color = (1, 0, 0, 1)\n"
    "try:\n"
    "    rojo.use_nodes = True\n"
    "    principal = rojo.node_tree.nodes.get('Principled BSDF')\n"
    "    principal.inputs['Base Color'].default_value = (1, 0, 0, 1)\n"
    "    principal.inputs['Emission Color'].default_value = (1, 0, 0, 1)\n"
    "    principal.inputs['Emission Strength'].default_value = 2.0\n"
    "except Exception:\n"
    "    pass\n"
    "malla.materials.append(rojo)\n"
    "marca = bpy.data.objects.new('Jaque_marca', malla)\n"
    "escena.collection.objects.link(marca)\n"
    "marca_ultima = [Vector((0, 0, a2.z + 0.03)), 0.001]      # donde y que tan grande estaba\n"
    "marca.location = marca_ultima[0]\n"
    "clave_escala(marca, 1, 0.001)\n"
    "marca.keyframe_insert(data_path='location', frame=1)\n"
    "\n"
    "def jaque(casilla):\n"
    "    \"\"\"Muestra (o quita con None) la marca roja en la casilla del rey, en el momento en que llega la jugada.\"\"\"\n"
    "    f = max(frame - 10, 2)\n"
    "    marca.location = marca_ultima[0]\n"
    "    marca.keyframe_insert(data_path='location', frame=f - 1)\n"
    "    clave_escala(marca, f - 1, marca_ultima[1])\n"
    "    if casilla is None:\n"
    "        marca_ultima[1] = 0.001\n"
    "    else:\n"
    "        pos = centro(casilla)\n"
    "        marca_ultima[0] = Vector((pos.x, pos.y, a2.z + 0.03))\n"
    "        marca_ultima[1] = 1.0\n"
    "    marca.location = marca_ultima[0]\n"
    "    marca.keyframe_insert(data_path='location', frame=f)\n"
    "    clave_escala(marca, f, marca_ultima[1])\n"
    "\n"
    "def abrir_cajon(letra, f):\n"
    "    if cajon_abierto[letra]:\n"
    "        return\n"
    "    cajon = cajones[letra]\n"
    "    lado = -1 if letra == 'B' else 1          # las blancas estan en y negativo\n"
    "    clave(cajon, f, cerrado[letra])\n"
    "    clave(cajon, f + 20, cerrado[letra] + Vector((0, lado * SALE_CAJON, 0)))\n"
    "    cajon_abierto[letra] = True\n"
    "\n"
    "def cerrar_cajones():\n"
    "    global frame\n"
    "    for letra, cajon in cajones.items():\n"
    "        if cajon_abierto[letra]:\n"
    "            lado = -1 if letra == 'B' else 1\n"
    "            clave(cajon, frame, cajon.location.copy())\n"
    "            clave(cajon, frame + 20, cerrado[letra])\n"
    "            for nombre in dentro[letra]:           # las piezas guardadas se van con el cajon\n"
    "                obj = pieza(nombre)\n"
    "                final = estado[nombre] + Vector((0, -lado * SALE_CAJON, 0))\n"
    "                clave(obj, frame, estado[nombre])\n"
    "                clave(obj, frame + 20, final)\n"
    "                estado[nombre] = final\n"
    "    frame += 20\n"
    "\n"
    "def ranura(nombre):\n"
    "    \"\"\"Casilla del cajon donde se guarda cada pieza (la ranura de su tipo) y como se acuesta.\"\"\"\n"
    "    tipo, letra, inicial = nombre.split('_')\n"
    "    lado = -1 if letra == 'B' else 1\n"
    "    peon = tipo == 'Peon'\n"
    "    if inicial[0] == 'p':                          # pieza coronada: queda entre las dos filas\n"
    "        x = -7.0 + 2.0 * 'abcdefgh'.index(inicial[1])\n"
    "        y = lado * 12.5\n"
    "    else:\n"
    "        x = -7.0 + 2.0 * 'abcdefgh'.index(inicial[0])\n"
    "        y = lado * (10.5 if peon else 14.6)\n"
    "    z = {'Peon': 0.76, 'Caballo': 0.84, 'Dama': 0.86}.get(tipo, 0.8)\n"
    "    giro_x = -90 if (letra == 'B') != peon else 90\n"
    "    return Vector((x, y, z)), radians(giro_x)\n"
    "\n"
    "def guardar(nombre, f):\n"
    "    \"\"\"La pieza capturada sale volando a su ranura del cajon y se acuesta (empieza en el frame f).\"\"\"\n"
    "    letra = nombre.split('_')[1]\n"
    "    obj = pieza(nombre)\n"
    "    pos = estado[nombre]\n"
    "    destino, giro_x = ranura(nombre)\n"
    "    arriba = pos + Vector((0, 0, 4.5))\n"
    "    rot0 = giro[nombre].copy()\n"
    "    rot1 = rot0.copy()\n"
    "    rot1.x = giro_x\n"
    "    rot1.z = 0\n"
    "    clave(obj, f, pos, rot0)\n"
    "    clave(obj, f + 15, arriba, rot0)\n"
    "    clave(obj, f + 30, destino + Vector((0, 0, 4.5)), rot1)\n"
    "    clave(obj, f + 40, destino, rot1)\n"
    "    estado[nombre] = destino\n"
    "    dentro[letra].append(nombre)\n"
    "\n"
    "def mover(nombre, de, a, captura=None, salto=1.0):\n"
    "    global frame\n"
    "    f0 = frame\n"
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
    "        clave(obj, f0 + 5 * i, pos, rot)\n"
    "    estado[nombre] = destino\n"
    "    fin = f0 + 5 * pasos\n"
    "    if captura:                               # la capturada se guarda cuando la otra ya va llegando\n"
    "        letra = captura.split('_')[1]\n"
    "        listo = f0 if cajon_abierto[letra] else f0 + 20\n"
    "        abrir_cajon(letra, f0)\n"
    "        arranque = max(f0 + int(0.6 * 5 * pasos), listo)\n"
    "        guardar(captura, arranque)\n"
    "        fin = max(fin, arranque + 40)\n"
    "    frame = fin + 10\n"
    "\n"
    "def coronar(peon, casilla, tipo, nuevo):\n"
    "    \"\"\"El peon se guarda en el cajon y en su casilla aparece la pieza nueva (copia de un molde).\"\"\"\n"
    "    global frame\n"
    "    letra = peon.split('_')[1]\n"
    "    molde = pieza(MOLDES[(tipo, letra)])\n"
    "    obj = molde.copy()\n"
    "    obj.name = nuevo\n"
    "    obj.animation_data_clear()\n"
    "    for coleccion in molde.users_collection:\n"
    "        coleccion.objects.link(obj)\n"
    "    llegada = estado[peon]\n"
    "    pos = Vector((llegada.x, llegada.y, altura[molde.name]))\n"
    "    obj.location = pos\n"
    "    obj.rotation_euler = giro[molde.name]\n"
    "    estado[nuevo] = pos\n"
    "    giro[nuevo] = giro[molde.name].copy()\n"
    "    f0 = frame - 10\n"
    "    arranque = f0 if cajon_abierto[letra] else f0 + 20\n"
    "    abrir_cajon(letra, f0)\n"
    "    guardar(peon, arranque)\n"
    "    clave_escala(obj, 1, 0.001)\n"
    "    clave_escala(obj, arranque + 10, 0.001)\n"
    "    clave_escala(obj, arranque + 25, 1.0)\n"
    "    frame = arranque + 50\n"
    "\n"
    "# ---- La partida ----\n";

/* Piezas que ya coronaron: 0 = no, si no, el tipo nuevo + 1 */
static int promoted[CHESS_PIECES];
static int check_shown = -1; /* casilla del rey con la marca roja, o -1 */

static void reset_state(void) {
  memset(promoted, 0, sizeof(promoted));
  check_shown = -1;
}

/* Tipo con el que juega la pieza ahora */
static int current_kind(int piece) {
  return promoted[piece] ? promoted[piece] - 1 : (int)chess_piece_kind(piece);
}

static const char *blender_kind(int kind) {
  switch (kind) {
    case KIND_PEON: return "Peon";
    case KIND_TORRE: return "Torre";
    case KIND_CABALLO: return "Caballo";
    case KIND_ALFIL: return "Alfil";
    case KIND_REINA: return "Dama";
    default: return "Rey";
  }
}

/*
 * Nombre del objeto de Blender de una pieza: Peon_B_e2, Dama_N_d8, ...
 * Una pieza coronada se llama Dama_B_pe (p + la columna de su peon).
 */
static void blender_name(int piece, char *buf, size_t size) {
  static ChessBoard start;
  static int ready = 0;
  if (!ready) {
    chess_board_init(&start);
    ready = 1;
  }
  char square[3];
  chess_square_name(start.square_of[piece], square);
  if (promoted[piece]) {
    snprintf(buf, size, "%s_%c_p%c", blender_kind(current_kind(piece)),
             chess_piece_is_white(piece) ? 'B' : 'N', square[0]);
  } else {
    snprintf(buf, size, "%s_%c_%s", blender_kind(chess_piece_kind(piece)),
             chess_piece_is_white(piece) ? 'B' : 'N', square);
  }
}

int blender_open(const char *path) {
  out = fopen(path, "w");
  if (out == NULL) {
    return 0;
  }
  reset_state();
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
  reset_state();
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
  int knight = current_kind(piece) == KIND_CABALLO;
  blender_name(piece, name, sizeof(name));
  chess_square_name(from, from_name);
  chess_square_name(to, to_name);

  char captured_name[32] = "";
  if (captured >= 0) {
    blender_name(captured, captured_name, sizeof(captured_name));
  }

  char line[160];
  if (captured >= 0) {
    snprintf(line, sizeof(line), "MOVE %s %s %s %s %s\n", name, from_name, to_name,
             knight ? "4.0" : "1.0", captured_name);
  } else {
    snprintf(line, sizeof(line), "MOVE %s %s %s %s\n", name, from_name, to_name,
             knight ? "4.0" : "1.0");
  }
  live_send(line);
  if (out == NULL) {
    moves_written++;
    return;
  }
  fprintf(out, "mover('%s', '%s', '%s'", name, from_name, to_name);
  if (captured >= 0) {
    fprintf(out, ", captura='%s'", captured_name);
  }
  if (knight) {
    fprintf(out, ", salto=4.0");
  }
  fprintf(out, ")\n");
  moves_written++;
}

void blender_record_promotion(int piece, int square, int kind) {
  if (out == NULL && live_socket < 0) {
    return;
  }
  char old_name[32];
  char new_name[32];
  char square_name[3];
  blender_name(piece, old_name, sizeof(old_name));
  promoted[piece] = kind + 1;
  blender_name(piece, new_name, sizeof(new_name));
  chess_square_name(square, square_name);

  char line[160];
  snprintf(line, sizeof(line), "PROMO %s %s %s %s\n", old_name, square_name,
           blender_kind(kind), new_name);
  live_send(line);
  if (out != NULL) {
    fprintf(out, "coronar('%s', '%s', '%s', '%s')\n", old_name, square_name,
            blender_kind(kind), new_name);
  }
}

void blender_record_check(int square) {
  if ((out == NULL && live_socket < 0) || square == check_shown) {
    return;
  }
  check_shown = square;
  if (square < 0) {
    live_send("JAQUE -\n");
    if (out != NULL) {
      fprintf(out, "jaque(None)\n");
    }
    return;
  }
  char square_name[3];
  char line[32];
  chess_square_name(square, square_name);
  snprintf(line, sizeof(line), "JAQUE %s\n", square_name);
  live_send(line);
  if (out != NULL) {
    fprintf(out, "jaque('%s')\n", square_name);
  }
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