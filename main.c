#include <stdio.h>
#include <string.h>

#define ENTER_ALT_SCREEN "\x1b[?1049h"
#define EXIT_ALT_SCREEN  "\x1b[?1049l"
#define CURSOR_HOME  "\x1b[H"

#define DOWN_KEY 'j'
#define UP_KEY 'k'
#define LEFT_KEY 'h'
#define RIGHT_KEY 'l'
#define INSERT_KEY 'i'
#define ESC_KEY 27
#define BACKSPACE_KEY 8

// ========================================
// Prevent terminal echo TODO: review this code 
// ========================================
#include <termios.h>
#include <unistd.h>
#include <stdlib.h>

// Variável global para reter a configuração original do TTY
struct termios orig_termios;

// Rotina de restauração a ser invocada via atexit()
void disableRawMode() {
  // TCSAFLUSH instrui a API a aguardar a conclusão do output pendente
  // e descartar qualquer input não lido antes de aplicar a mudança.
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios) == -1) {
      perror("tcsetattr falhou na restauração");
      exit(1);
  }
}

// Rotina de transição de estado do terminal
void enableRawMode() {
  // 1. Extrai a configuração atual do file descriptor da standard input (0)
  if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) {
      perror("tcgetattr falhou");
      exit(1);
  }
  
  // 2. Registra o callback de restauração no call stack de encerramento do processo
  atexit(disableRawMode);

  // 3. Realiza a cópia da struct para manipulação bitwise
  struct termios raw = orig_termios;

  // 4. Manipulação de c_lflag (Local Flags):
  // Desliga ECHO (inibe a impressão autônoma do input no stdout)
  // Desliga ICANON (habilita leitura byte-a-byte, desabilitando o line-buffering)
  raw.c_lflag &= ~(ECHO | ICANON);

  // 5. Aplica a nova máscara de configuração ao TTY
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
      perror("tcsetattr falhou ao aplicar raw mode");
      exit(1);
  }
}

// ========================================
// Prevent terminal end 
// ========================================

struct direction
{
  int row;
  int column;
};
struct cursor
{
  int row;
  int column;
};
struct editorRow
{
  int index;
  int size;
  char *chars;
};

struct editorConfig
{
  int numRows;
  struct editorRow *row;
};

void printFileContent(FILE *file) {
  char line[4096];
  while (fgets(line, sizeof(line), file) != NULL) {
    printf("%s", line);
  }
}

void updateCursorOnScreen(struct cursor *c) {
  printf("\x1b[%d;%dH", c->row, c->column);
}

void moveCursor(struct cursor *c, struct direction *d) {
  c->row += d->row;
  c->column += d->column;

  if(c->row < 1) c->row = 1;
  if(c->column < 1) c->column = 1;
  updateCursorOnScreen(c);
}

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
    return 1;
  }
  FILE *file = fopen(argv[1], "a+");
  if (file == NULL) {
    printf("Error opening file!\n");
    return 1;
  }

  printf("%s", ENTER_ALT_SCREEN);
  printf("%s", CURSOR_HOME);
  fflush(stdout);
  printFileContent(file);
  
  struct cursor c = {row: 1, column: 1};
  updateCursorOnScreen(&c);

  enableRawMode();

  enum EditorMode { NORMAL_MODE, INSERT_MODE };
  enum EditorMode current_mode = NORMAL_MODE;

  char c_in;
  for(;;){
    fflush(stdout);
    
    if (read(STDIN_FILENO, &c_in, 1) != 1) continue;

    if (current_mode == NORMAL_MODE) {
      switch (c_in)
      {
        case DOWN_KEY:
          moveCursor(&c, &(struct direction){row: 1, column: 0});
          break;
        case UP_KEY:
          moveCursor(&c, &(struct direction){row: -1, column: 0});
          break;
        case LEFT_KEY:
          moveCursor(&c, &(struct direction){row: 0, column: -1});
          break;
        case RIGHT_KEY:
          moveCursor(&c, &(struct direction){row: 0, column: 1});
          break;
        case INSERT_KEY:
          current_mode = INSERT_MODE;
          break;
        default:
          break;
      }
    }
    else if (current_mode == INSERT_MODE) {
      switch (c_in)
      {
      case ESC_KEY:
        current_mode = NORMAL_MODE;
        break;
      case BACKSPACE_KEY:
        moveCursor(&c, &(struct direction){row: 0, column: -1});
        write(STDOUT_FILENO, "\b", 1);
        break;
      default:
        write(STDOUT_FILENO, &c_in, 1);
        moveCursor(&c, &(struct direction){row: 0, column: 1});
        break;
      }
    }
  }

  // if (fgets(user_input, sizeof(user_input), stdin) != NULL) {

  //   user_input[strcspn(user_input, "\n")] = 0;

  //   fprintf(file, "%s", user_input);
  //   fprintf(file, "\n");
  // } else {
  //   printf("Error reading input.\n");
  // }

  disableRawMode();
  printf("%s", EXIT_ALT_SCREEN);
  fclose(file);
  return 0;
}