#ifndef PLAY_H
#define PLAY_H

/*
 * Modo de juego (--jugar): dos personas juegan por turnos escribiendo
 * las jugadas en la terminal. Cada jugada se valida con las reglas del
 * ajedrez de Dapson. Si hay --blender, la partida jugada se guarda como
 * script de Blender.
 *
 * Devuelve 1 si termino bien.
 */
int play_interactive(void);

#endif