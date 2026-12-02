#include "play.h"

#include "blender.h"
#include "chess.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Modo de juego: blancas y negras escriben sus jugadas por turnos */

static char piece_letter(int piece) {
  static const char letters[] = {'P', 'T', 'C', 'A', 'D', 'R'};
  char letter = letters[chess_piece_kind(piece)];
  return chess_piece_is_white(piece) ? letter : (char)tolower(letter);
}

/* Dibuja el tablero: mayusculas = blancas, minusculas = negras */
static void print_board(const ChessBoard *board) {
  printf("\n");
  for (int rank = 7; rank >= 0; rank--) {
    printf("  %d ", rank + 1);
    for (int file = 0; file < 8; file++) {
      int piece = board->piece_at[rank * 8 + file];
      printf(" %c", piece < 0 ? '.' : piece_letter(piece));
    }
    printf("\n");
  }
  printf("\n     a b c d e f g h\n\n");
}

static void print_help(void) {
  printf("Escriba la jugada asi:   peon_b5 e4     (o: peon_b5 hacia e4)\n");
  printf("Otros comandos:  tablero   ayuda   salir\n");
  printf("Blancas = _b (mayusculas),  negras = _n (minusculas)\n\n");
}

int play_interactive(void) {
  ChessBoard board;
  chess_board_init(&board);

  printf("=== Dapson: modo de dos jugadores ===\n");
  print_help();
  print_board(&board);

  char line[128];
  for (;;) {
    printf("Turno de las %s > ", board.white_to_move ? "blancas" : "negras");
    fflush(stdout);
    if (fgets(line, sizeof(line), stdin) == NULL) {
      break; /* fin de la entrada */
    }

    char first[64] = "";
    char second[64] = "";
    char third[64] = "";
    int words = sscanf(line, "%63s %63s %63s", first, second, third);
    if (words <= 0) {
      continue;
    }
    if (strcmp(first, "salir") == 0) {
      break;
    }
    if (strcmp(first, "tablero") == 0) {
      print_board(&board);
      continue;
    }
    if (strcmp(first, "ayuda") == 0) {
      print_help();
      continue;
    }

    /* acepta "peon_b5 e4" y tambien "peon_b5 hacia e4" */
    const char *square_text = second;
    if (words == 3 && strcmp(second, "hacia") == 0) {
      square_text = third;
    } else if (words != 2) {
      printf("No entendi. Escriba por ejemplo: peon_b5 e4\n");
      continue;
    }

    int piece = chess_piece_from_name(first);
    int to = chess_square_from_name(square_text);
    if (piece < 0) {
      printf("La pieza '%s' no existe. Ejemplos: peon_b5, caballo_n1, reina_b\n", first);
      continue;
    }
    if (to < 0) {
      printf("La casilla '%s' no existe (van de a1 a h8).\n", square_text);
      continue;
    }

    int from = board.square_of[piece];
    int captured;
    char message[160];
    if (!chess_move(&board, piece, to, &captured, message, sizeof(message))) {
      printf("Jugada ilegal: %s\n", message);
      continue;
    }

    blender_record_move(piece, from, to, captured);

    char from_name[3];
    char to_name[3];
    chess_square_name(from, from_name);
    chess_square_name(to, to_name);
    if (captured >= 0) {
      printf("%s: %s -> %s (captura a %s)\n", chess_piece_name(piece), from_name,
             to_name, chess_piece_name(captured));
    } else {
      printf("%s: %s -> %s\n", chess_piece_name(piece), from_name, to_name);
    }
    print_board(&board);

    if (captured >= 0 && chess_piece_kind(captured) == KIND_REY) {
      printf("Se capturo el rey: fin de la partida. Ganan las %s.\n",
             chess_piece_is_white(piece) ? "blancas" : "negras");
      break;
    }
  }
  return 1;
}