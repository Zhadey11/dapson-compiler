#ifndef BLENDER_H
#define BLENDER_H

/*
 * Generador de Blender.
 *
 * Dos formas de llevar la partida a Blender:
 *
 *  --blender salida.py   cada "mover" que se ejecuta bien se anota en un
 *                        script de Python. Ese script se corre dentro de
 *                        Blender (Scripting > Run Script) con la escena
 *                        ajedrez.blend abierta y anima la partida.
 *
 *  --vivo direccion:puerto   cada jugada se envia por red a Blender (que
 *                        corre blender/receptor.py) y se anima en el momento.
 */

/* Abre el archivo de salida y escribe el encabezado. Devuelve 1 si pudo. */
int blender_open(const char *path);

/* Se conecta al receptor de Blender (ej. "10.0.2.2:5005"). Devuelve 1 si pudo. */
int blender_connect(const char *host_port);


/* Anota una jugada (casillas de 0 a 63, captured = pieza capturada o -1) */
void blender_record_move(int piece, int from, int to, int captured);

/* Un peon llego a la ultima fila y corono: se cambia por la pieza "kind" (KIND_*) */
void blender_record_promotion(int piece, int square, int kind);

/* Marca en rojo la casilla del rey en jaque (square de 0 a 63), o la quita con -1 */
void blender_record_check(int square);

/* Escribe el final del script y cierra el archivo */
void blender_close(void);

#endif