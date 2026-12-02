# Receptor en vivo de Dapson para Blender.
#
# Como usarlo:
#   1. Abrir ajedrez.blend en Blender.
#   2. Scripting > abrir este archivo > Run Script (se corre UNA vez).
#   3. En la terminal del compilador:   ./dapson --vivo 10.0.2.2:5005 examples/ejemplo_01_mate_pastor.dap
#      (o con dos jugadores:            ./dapson --jugar --vivo 10.0.2.2:5005 )
# Cada jugada que Dapson valida se anima en Blender en el momento.
# Para detenerlo: volver a correr este script o cerrar Blender.

import socket
from math import radians

import bpy
from mathutils import Vector

PUERTO = 5005
PREFIJOS = ('Peon_', 'Torre_', 'Caballo_', 'Alfil_', 'Dama_', 'Rey_')
SALE_CAJON = 5.5   # cuanto se abre el cajon

# ---- si el script ya estaba corriendo, se detiene antes de empezar de nuevo ----
viejo = bpy.app.driver_namespace.get('dapson_receptor')
if viejo is not None:
    try:
        bpy.app.timers.unregister(viejo['tick'])
    except Exception:
        pass
    for s in viejo['sockets']:
        try:
            s.close()
        except Exception:
            pass


def pieza(nombre):
    return bpy.data.objects[nombre]


# ---- posicion inicial de cada pieza (frame 1) y limpieza de la animacion vieja ----
escena = bpy.context.scene
escena.frame_set(1)
piezas = [o for o in bpy.data.objects if o.name.startswith(PREFIJOS)]
cajones = {'B': pieza('Cajon-blancas'), 'N': pieza('Cajon-Negras')}
inicio = {o.name: o.location.copy() for o in piezas}
giro = {o.name: o.rotation_euler.copy() for o in piezas}
cerrado = {k: c.location.copy() for k, c in cajones.items()}
for o in piezas + list(cajones.values()):
    o.animation_data_clear()

a2 = inicio['Peon_B_a2']
PASO_COL = (inicio['Peon_B_h2'] - a2) / 7
PASO_FIL = (inicio['Peon_N_a7'] - a2) / 5

estado = {}
cajon_abierto = {}
guardadas = {}


def centro(casilla):
    col = 'abcdefgh'.index(casilla[0])
    fil = int(casilla[1])
    return a2 + PASO_COL * col + PASO_FIL * (fil - 2)


def reiniciar():
    """Deja todas las piezas en su posicion inicial."""
    for o in piezas:
        o.location = inicio[o.name]
        o.rotation_euler = giro[o.name]
        o.scale = (1, 1, 1)
        estado[o.name] = inicio[o.name].copy()
    for k, c in cajones.items():
        c.location = cerrado[k]
        cajon_abierto[k] = False
        guardadas[k] = 0


reiniciar()


# ---- animaciones: cada "yield" es un cuadro (1/24 de segundo) ----
def abrir_cajon(letra):
    if cajon_abierto[letra]:
        return
    lado = -1 if letra == 'B' else 1
    cajon = cajones[letra]
    for i in range(1, 21):
        cajon.location = cerrado[letra] + Vector((0, lado * SALE_CAJON * i / 20, 0))
        yield
    cajon_abierto[letra] = True


def cerrar_cajones():
    for letra, cajon in cajones.items():
        if cajon_abierto[letra]:
            lado = -1 if letra == 'B' else 1
            for i in range(1, 21):
                cajon.location = cerrado[letra] + Vector((0, lado * SALE_CAJON * (1 - i / 20), 0))
                yield
            cajon_abierto[letra] = False


def guardar(nombre):
    """La pieza capturada sale volando al cajon de su color y se acuesta."""
    letra = nombre.split('_')[1]
    yield from abrir_cajon(letra)
    obj = pieza(nombre)
    lado = -1 if letra == 'B' else 1
    n = guardadas[letra]
    guardadas[letra] += 1
    pos = estado[nombre]
    destino = Vector((-7.0 + 2.0 * (n % 8), lado * (11.5 + 2.0 * (n // 8)), 0.8))
    arriba = pos + Vector((0, 0, 4.5))
    rot0 = giro[nombre].copy()
    rot1 = rot0.copy()
    rot1.x = radians(-90)
    for i in range(1, 16):                      # sube
        obj.location = pos.lerp(arriba, i / 15)
        yield
    for i in range(1, 16):                      # vuela al cajon
        t = i / 15
        obj.location = arriba.lerp(destino + Vector((0, 0, 4.5)), t)
        obj.rotation_euler.x = rot0.x + (rot1.x - rot0.x) * t
        yield
    for i in range(1, 11):                      # baja
        obj.location = (destino + Vector((0, 0, 4.5))).lerp(destino, i / 10)
        yield
    estado[nombre] = destino


def mover(nombre, de, a, salto, captura=None):
    if captura:
        yield from guardar(captura)
    obj = pieza(nombre)
    ini = estado[nombre].copy()
    fin = ini + (centro(a) - centro(de))
    casillas = max(abs(ord(a[0]) - ord(de[0])), abs(int(a[1]) - int(de[1])))
    cuadros = 5 * (4 + 2 * casillas)
    for i in range(1, cuadros + 1):
        t = i / cuadros
        pos = ini.lerp(fin, t)
        pos.z = ini.z + 4 * salto * t * (1 - t)  # salto en parabola
        obj.location = pos
        yield
    estado[nombre] = fin
    for _ in range(10):                         # pausa corta entre jugadas
        yield


# ---- servidor: recibe las jugadas de Dapson ----
servidor = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
servidor.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
servidor.bind(('0.0.0.0', PUERTO))
servidor.listen(1)
servidor.setblocking(False)

sockets = [servidor]
conexion = {'sock': None, 'buffer': ''}
cola = []          # jugadas pendientes (cada una es un generador)
actual = {'gen': None}


def procesar(linea):
    partes = linea.split()
    if not partes:
        return
    if partes[0] == 'NUEVA':
        cola.clear()
        actual['gen'] = None
        reiniciar()
        print('Dapson: partida nueva')
    elif partes[0] == 'MOVE':
        # MOVE nombre de a salto [captura]
        nombre, de, a, salto = partes[1], partes[2], partes[3], float(partes[4])
        captura = partes[5] if len(partes) > 5 else None
        cola.append(mover(nombre, de, a, salto, captura))
        print('Dapson:', nombre, de, '->', a, '(captura ' + captura + ')' if captura else '')
    elif partes[0] == 'FIN':
        cola.append(cerrar_cajones())


def tick():
    # 1. conexion nueva
    try:
        sock, _ = servidor.accept()
        sock.setblocking(False)
        if conexion['sock'] is not None:
            conexion['sock'].close()
        conexion['sock'] = sock
        conexion['buffer'] = ''
        sockets.append(sock)
    except BlockingIOError:
        pass
    except OSError:
        pass
    # 2. lineas recibidas
    sock = conexion['sock']
    if sock is not None:
        try:
            datos = sock.recv(4096)
            if datos:
                conexion['buffer'] += datos.decode('utf-8', 'replace')
                while '\n' in conexion['buffer']:
                    linea, conexion['buffer'] = conexion['buffer'].split('\n', 1)
                    procesar(linea)
            else:
                sock.close()
                conexion['sock'] = None
        except BlockingIOError:
            pass
        except OSError:
            conexion['sock'] = None
    # 3. un cuadro de la animacion actual
    if actual['gen'] is None and cola:
        actual['gen'] = cola.pop(0)
    if actual['gen'] is not None:
        try:
            next(actual['gen'])
        except StopIteration:
            actual['gen'] = None
        try:
            bpy.context.view_layer.update()
            for ventana in bpy.context.window_manager.windows:
                for area in ventana.screen.areas:
                    area.tag_redraw()
        except Exception:
            pass
    return 1 / 24


bpy.app.driver_namespace['dapson_receptor'] = {'tick': tick, 'sockets': sockets}
bpy.app.timers.register(tick, persistent=True)
print('Dapson: receptor listo en el puerto', PUERTO)