#include "ast.h"
#include "blender.h"
#include "lexer.h"
#include "play.h"
#include "runtime.h"
#include "semantic.h"
#include "symbol_table.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern FILE *yyin;        /* archivo de entrada de Flex */
extern int yyparse(void); /* punto de entrada de Bison  */
extern ASTNode *ast_root; /* raiz del AST (parser.y)    */
extern int syntax_errors;

static void print_usage(const char *program) {
  fprintf(stderr, "Uso: %s [-d] [--blender salida.py] archivo.dap\n", program);
  fprintf(stderr, "  -d   modo detalle: muestra el AST, la tabla del AST y la tabla de simbolos\n");
  fprintf(stderr, "  --blender salida.py   genera el script de Blender con la partida\n");
  fprintf(stderr, "  --vivo direccion:puerto   envia cada jugada a Blender en vivo (receptor.py)\n");
  fprintf(stderr, "  --reiniciar direccion:puerto   deja el tablero de Blender en su posicion inicial\n");
  fprintf(stderr, "  --jugar   modo de dos jugadores (se escriben las jugadas; guarda partida.py)\n");
}

int main(int argc, char **argv) {
  int debug = 0;
  const char *path = NULL;
  const char *blender_path = NULL; /* archivo .py para Blender */
  const char *live_address = NULL; /* --vivo 10.0.2.2:5005 */
  const char *reset_address = NULL; /* --reiniciar 10.0.2.2:5005 */
  int play_mode = 0;               /* --jugar, dos jugadores */

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-d") == 0) {
      debug = 1;
    } else if (strcmp(argv[i], "--jugar") == 0) {
      play_mode = 1;
    } else if (strcmp(argv[i], "--reiniciar") == 0 && i + 1 < argc) {
      reset_address = argv[++i];
    } else if (strcmp(argv[i], "--vivo") == 0 && i + 1 < argc) {
      live_address = argv[++i];
    } else if (strcmp(argv[i], "--blender") == 0 && i + 1 < argc) {
      blender_path = argv[++i];
    } else if (argv[i][0] == '-' || path != NULL) {
      print_usage(argv[0]);
      return EXIT_FAILURE;
    } else {
      path = argv[i];
    }
  }

  /* reinicia el tablero de Blender y termina */
  if (reset_address != NULL) {
    if (!blender_connect(reset_address)) {
      return EXIT_FAILURE;
    }
    blender_close();
    printf("Tablero de Blender reiniciado\n");
    return EXIT_SUCCESS;
  }

  /* modo de dos jugadores, no necesita archivo .dap */
  if (play_mode) {
    if (blender_path == NULL && live_address == NULL) {
      blender_path = "partida.py";
    }
    if (blender_path != NULL && !blender_open(blender_path)) {
      perror("No se pudo crear el script de Blender");
      return EXIT_FAILURE;
    }
    if (live_address != NULL && !blender_connect(live_address)) {
      blender_close();
      return EXIT_FAILURE;
    }
    int ok = play_interactive();
    blender_close();
    if (blender_path != NULL) {
      printf("Partida guardada en %s\n", blender_path);
    }
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
  }

  if (path == NULL) {
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  yyin = fopen(path, "r");
  if (yyin == NULL) {
    perror("No se pudo abrir el archivo");
    return EXIT_FAILURE;
  }

  SymbolTable table;
  symbol_table_init(&table);
  int status = EXIT_SUCCESS;

  /* Fase 1 y 2: analisis lexico + sintactico (Flex + Bison) -> AST */
  yyparse();
  fclose(yyin);

  if (lexical_errors > 0 || syntax_errors > 0) {
    fprintf(stderr, "\nCompilacion detenida: %d error(es) lexico(s), %d sintactico(s).\n",
            lexical_errors, syntax_errors);
    free_ast(ast_root);
    symbol_table_destroy(&table);
    return EXIT_FAILURE;
  }

  /* Fase 3: analisis semantico -> tabla de simbolos + tipos en el AST */
  int semantic_errors = semantic_analyze(ast_root, &table);

  if (debug) {
    printf("=== AST (arbol) ===\n");
    print_ast_tree(ast_root);
    printf("\n=== AST Table ===\n");
    print_ast_table(ast_root);
    printf("\n");
  }

  if (semantic_errors > 0) {
    fprintf(stderr, "\nCompilacion detenida: %d error(es) semantico(s).\n",
            semantic_errors);
    if (debug) {
      printf("=== Tabla de simbolos ===\n");
      symbol_table_print(&table);
      if (table.func_count > 0) {
        printf("\n=== Funciones ===\n");
        function_table_print(&table);
      }
    }
    free_ast(ast_root);
    symbol_table_destroy(&table);
    return EXIT_FAILURE;
  }

  /* si se pidio --blender, se abre el script de salida */
  if (blender_path != NULL && !blender_open(blender_path)) {
    perror("No se pudo crear el script de Blender");
    free_ast(ast_root);
    symbol_table_destroy(&table);
    return EXIT_FAILURE;
  }

  /* si se pidio --vivo, se conecta con el receptor de Blender */
  if (live_address != NULL && !blender_connect(live_address)) {
    blender_close();
    free_ast(ast_root);
    symbol_table_destroy(&table);
    return EXIT_FAILURE;
  }

  /* Fase 4: ejecucion del programa */
  if (debug) {
    printf("=== Ejecucion ===\n");
  }
  if (!execute_program(ast_root, &table)) {
    status = EXIT_FAILURE;
  }

  if (debug) {
    printf("\n=== Tabla de simbolos ===\n");
    symbol_table_print(&table);
    if (table.func_count > 0) {
      printf("\n=== Funciones ===\n");
      function_table_print(&table);
    }
  }

  blender_close(); /* termina el script de Blender */
  runtime_release_arrays(); /* libera todos los arreglos al final */
  free_ast(ast_root);
  symbol_table_destroy(&table);
  return status;
}