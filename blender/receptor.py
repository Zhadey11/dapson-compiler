import re
import socket
from math import radians

import bpy
from mathutils import Vector

PUERTO = 5005
PREFIJOS = ('Peon_', 'Torre_', 'Caballo_', 'Alfil_', 'Dama_', 'Rey_')
SALE_CAJON = 5.5   # cuanto se abre el cajon
VELOCIDAD = 2      # 1 = lento, 2 = mas rapido, 3 = muy rapido
# pieza de la que se copia el modelo cuando un peon corona
MOLDES = {('Dama', 'B'): 'Dama_B_d1', ('Dama', 'N'): 'Dama_N_d8',
          ('Torre', 'B'): 'Torre_B_a1', ('Torre', 'N'): 'Torre_N_a8',
          ('Caballo', 'B'): 'Caballo_B_b1', ('Caballo', 'N'): 'Caballo_N_b8',
          ('Alfil', 'B'): 'Alfil_B_c1', ('Alfil', 'N'): 'Alfil_N_c8'}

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


def es_coronada(nombre):
    return re.fullmatch(r'(Dama|Torre|Caballo|Alfil)_[BN]_p[a-h]', nombre) is not None


# piezas coronadas y marca de una corrida anterior
for o in list(bpy.data.objects):
    if o.name == 'Jaque_marca' or es_coronada(o.name):
        bpy.data.objects.remove(o, do_unlink=True)

escena = bpy.context.scene
piezas = [o for o in bpy.data.objects if o.name.startswith(PREFIJOS)]
cajones = {'B': pieza('Cajon-blancas'), 'N': pieza('Cajon-Negras')}
base = bpy.app.driver_namespace.get('dapson_inicio')
if base is None:
    escena.frame_set(1)
    base = {
        'inicio': {o.name: o.location.copy() for o in piezas},
        'giro': {o.name: o.rotation_euler.copy() for o in piezas},
        'cerrado': {k: c.location.copy() for k, c in cajones.items()},
    }
    bpy.app.driver_namespace['dapson_inicio'] = base
inicio, giro, cerrado = base['inicio'], base['giro'], base['cerrado']
for o in piezas + list(cajones.values()):
    o.animation_data_clear()

a2 = inicio['Peon_B_a2']
PASO_COL = (inicio['Peon_B_h2'] - a2) / 7
PASO_FIL = (inicio['Peon_N_a7'] - a2) / 5

estado = {}
cajon_abierto = {}
dentro = {'B': [], 'N': []}
promovidas = []


def centro(casilla):
    col = 'abcdefgh'.index(casilla[0])
    fil = int(casilla[1])
    return a2 + PASO_COL * col + PASO_FIL * (fil - 2)


def etiquetas():
    for o in [o for o in bpy.data.objects if o.name.startswith('Etq_')]:
        bpy.data.objects.remove(o, do_unlink=True)
    color = bpy.data.materials.get('Etq_color') or bpy.data.materials.new('Etq_color')
    color.diffuse_color = (0.95, 0.88, 0.7, 1)
    lugares = []
    for i, c in enumerate('abcdefgh'):
        for y in (-8.8, 8.8):
            lugares.append((c, -7.0 + 2.0 * i, y))
    for i in range(8):
        for x in (-8.8, 8.8):
            lugares.append((str(i + 1), x, -7.0 + 2.0 * i))
    for texto, x, y in lugares:
        curva = bpy.data.curves.new('Etq_' + texto, 'FONT')
        curva.body = texto
        curva.size = 0.8
        curva.align_x = 'CENTER'
        curva.align_y = 'CENTER'
        curva.materials.append(color)
        obj = bpy.data.objects.new('Etq_' + texto, curva)
        obj.location = (x, y, 1.82)
        escena.collection.objects.link(obj)


etiquetas()


def crear_marca():
    """El cuadro rojo que se pone en la casilla del rey cuando esta en jaque."""
    malla = bpy.data.meshes.new('Jaque_marca')
    malla.from_pydata([(-0.9, -0.9, 0), (0.9, -0.9, 0), (0.9, 0.9, 0), (-0.9, 0.9, 0)],
                      [], [(0, 1, 2, 3)])
    rojo = bpy.data.materials.new('Jaque_rojo')
    rojo.diffuse_color = (1, 0, 0, 1)
    try:
        rojo.use_nodes = True
        principal = rojo.node_tree.nodes.get('Principled BSDF')
        principal.inputs['Base Color'].default_value = (1, 0, 0, 1)
        principal.inputs['Emission Color'].default_value = (1, 0, 0, 1)
        principal.inputs['Emission Strength'].default_value = 2.0
    except Exception:
        pass
    malla.materials.append(rojo)
    obj = bpy.data.objects.new('Jaque_marca', malla)
    escena.collection.objects.link(obj)
    obj.scale = (0.001, 0.001, 0.001)
    return obj


marca = crear_marca()


def reiniciar():
    """Deja todas las piezas en su posicion inicial y quita lo de la partida anterior."""
    for nombre in promovidas:
        obj = bpy.data.objects.get(nombre)
        if obj is not None:
            bpy.data.objects.remove(obj, do_unlink=True)
        estado.pop(nombre, None)
        giro.pop(nombre, None)
    promovidas.clear()
    marca.scale = (0.001, 0.001, 0.001)
    for o in piezas:
        o.location = inicio[o.name]
        o.rotation_euler = giro[o.name]
        o.scale = (1, 1, 1)
        estado[o.name] = inicio[o.name].copy()
    for k, c in cajones.items():
        c.location = cerrado[k]
        cajon_abierto[k] = False
        dentro[k] = []


reiniciar()


def avanzar(gen):
    try:
        next(gen)
        return gen
    except StopIteration:
        return None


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
                for nombre in dentro[letra]:
                    pieza(nombre).location = estado[nombre] + Vector((0, -lado * SALE_CAJON * i / 20, 0))
                yield
            for nombre in dentro[letra]:
                estado[nombre] = estado[nombre] + Vector((0, -lado * SALE_CAJON, 0))
            cajon_abierto[letra] = False


def ranura(nombre):
    tipo, letra, ini = nombre.split('_')
    lado = -1 if letra == 'B' else 1
    peon = tipo == 'Peon'
    if ini[0] == 'p':                          # pieza coronada: queda entre las dos filas
        x = -7.0 + 2.0 * 'abcdefgh'.index(ini[1])
        y = lado * 12.5
    else:
        x = -7.0 + 2.0 * 'abcdefgh'.index(ini[0])
        y = lado * (10.5 if peon else 14.6)
    z = {'Peon': 0.76, 'Caballo': 0.84, 'Dama': 0.86}.get(tipo, 0.8)
    giro_x = -90 if (letra == 'B') != peon else 90
    return Vector((x, y, z)), radians(giro_x)


def guardar(nombre):
    letra = nombre.split('_')[1]
    obj = pieza(nombre)
    pos = estado[nombre]
    destino, giro_x = ranura(nombre)
    arriba = pos + Vector((0, 0, 4.5))
    rot0 = giro[nombre].copy()
    for i in range(1, 16):
        obj.location = pos.lerp(arriba, i / 15)
        yield
    for i in range(1, 16):
        t = i / 15
        obj.location = arriba.lerp(destino + Vector((0, 0, 4.5)), t)
        obj.rotation_euler.x = rot0.x + (giro_x - rot0.x) * t
        obj.rotation_euler.z = rot0.z * (1 - t)
        yield
    for i in range(1, 11):
        obj.location = (destino + Vector((0, 0, 4.5))).lerp(destino, i / 10)
        yield
    estado[nombre] = destino
    dentro[letra].append(nombre)


def mover(nombre, de, a, salto, captura=None):
    obj = pieza(nombre)
    ini = estado[nombre].copy()
    fin = ini + (centro(a) - centro(de))
    casillas = max(abs(ord(a[0]) - ord(de[0])), abs(int(a[1]) - int(de[1])))
    cuadros = 5 * (4 + 2 * casillas)
    letra = captura.split('_')[1] if captura else None
    abrir = abrir_cajon(letra) if captura else None
    quitar = None
    arranque = int(cuadros * 0.6)
    i = 0
    while True:
        i += 1
        if i <= cuadros:
            t = i / cuadros
            pos = ini.lerp(fin, t)
            pos.z = ini.z + 4 * salto * t * (1 - t)
            obj.location = pos
            if i == cuadros:
                estado[nombre] = fin
        if abrir is not None:
            abrir = avanzar(abrir)
        if captura and quitar is None and i >= arranque and cajon_abierto[letra] \
                and captura not in dentro[letra]:
            quitar = guardar(captura)
        if quitar is not None:
            quitar = avanzar(quitar)
        yield
        if i >= cuadros and (not captura or captura in dentro[letra]):
            break
    for _ in range(10):
        yield


def coronar(peon, casilla, tipo, nuevo):
    """El peon se guarda en el cajon y en su casilla aparece la pieza nueva (copia de un molde)."""
    letra = peon.split('_')[1]
    molde = pieza(MOLDES[(tipo, letra)])
    obj = molde.copy()
    obj.name = nuevo
    obj.animation_data_clear()
    for coleccion in molde.users_collection:
        coleccion.objects.link(obj)
    llegada = estado[peon]
    pos = Vector((llegada.x, llegada.y, inicio[molde.name].z))
    obj.location = pos
    obj.rotation_euler = giro[molde.name]
    obj.scale = (0.001, 0.001, 0.001)
    estado[nuevo] = pos
    giro[nuevo] = giro[molde.name].copy()
    promovidas.append(nuevo)
    yield from abrir_cajon(letra)
    quitar = guardar(peon)
    i = 0
    while quitar is not None or i < 25:
        i += 1
        if quitar is not None:
            quitar = avanzar(quitar)
        if i > 10:
            s = min(1.0, 0.001 + (i - 10) / 15)
            obj.scale = (s, s, s)
        yield


def jaque(casilla):
    """Pone la marca roja en la casilla del rey en jaque (o la quita con '-')."""
    if casilla == '-':
        marca.scale = (0.001, 0.001, 0.001)
    else:
        pos = centro(casilla)
        marca.location = (pos.x, pos.y, a2.z + 0.03)
        marca.scale = (1, 1, 1)
    yield


servidor = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
servidor.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
servidor.bind(('0.0.0.0', PUERTO))
servidor.listen(1)
servidor.setblocking(False)

sockets = [servidor]
conexion = {'sock': None, 'buffer': ''}
cola = []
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
        nombre, de, a, salto = partes[1], partes[2], partes[3], float(partes[4])
        captura = partes[5] if len(partes) > 5 else None
        cola.append(mover(nombre, de, a, salto, captura))
        print('Dapson:', nombre, de, '->', a, '(captura ' + captura + ')' if captura else '')
    elif partes[0] == 'PROMO':
        cola.append(coronar(partes[1], partes[2], partes[3], partes[4]))
        print('Dapson: corona', partes[1], 'a', partes[3])
    elif partes[0] == 'JAQUE':
        cola.append(jaque(partes[1]))
    elif partes[0] == 'FIN':
        cola.append(cerrar_cajones())


def tick():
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
    for _ in range(VELOCIDAD):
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