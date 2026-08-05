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

void getCurrentFileContent(FILE *file, char fileContent[4096][4096]) {
  char line[4096];
  int linePointer = 0;

  while (fgets(line, sizeof(line), file) != NULL) {
    if (linePointer >= 4096) break;
    
    strncpy(fileContent[linePointer], line, 4096 - 1);
    linePointer++;
  }
}

void saveFileContent(FILE *file, char fileContent[4096][4096]) {
  rewind(file);
  for (int i = 0; i < 4096; i++) {
    fputs(fileContent[i], file);
  }
  fflush(file);
}

void printFileContent(char fileContent[4096][4096], int rowSize) {
  for (int i = 0; i < rowSize; i++) {
    printf("%s", fileContent[i]);
  }
}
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

void updateCursorOnScreen(struct cursor *c) {
  printf("\x1b[%d;%dH", c->row, c->column);
}

void moveCursor(struct cursor *c, struct direction *d) {
  c->row += d->row;
  c->column += d->column;

  if(c->row < 0) c->row = 0;
  if(c->column < 0) c->column = 0;
  updateCursorOnScreen(c);
}

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Please provide a filename.\n");
    return 1;
  }
  FILE *file = fopen(argv[1], "r+");
  if (file == NULL) {
    printf("Error opening file!\n");
    return 1;
  }

  const int rowSize = 4096;
  const int columnSize = 4096;
  char (*fileContent)[columnSize] = malloc(rowSize * sizeof(*fileContent));

  if (fileContent == NULL) {
    return 1; 
  }

  getCurrentFileContent(file, fileContent);

  printf("%s", ENTER_ALT_SCREEN);
  printf("%s", CURSOR_HOME);
  fflush(stdout);
  printFileContent(fileContent, rowSize);
  
  struct cursor c = {row: 0, column: 0};
  updateCursorOnScreen(&c);

  enableRawMode();

  enum EditorMode { NORMAL_MODE, INSERT_MODE, COMMAND_MODE };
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
        case ':':
          current_mode = COMMAND_MODE;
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
      default:
        write(STDOUT_FILENO, &c_in, 1);
        fileContent[c.row][c.column] = c_in;
        moveCursor(&c, &(struct direction){row: 0, column: 1});
        //saveChar()
        break;
      }
    }
    else if (current_mode == COMMAND_MODE){
      raw.c_lflag &= ~(ECHO | ICANON);
      tcsetattr(STDIN_FILENO, TCSADRAIN, &raw);
      switch (c_in){
        case 'q':
          saveFileContent(file, fileContent);
          return 0;
        default:
          break;
      }
    }
  }

  free(fileContent);
  fclose(file);
  disableRawMode();
  printf("%s", EXIT_ALT_SCREEN);
  printf("%s", CURSOR_HOME);
  fflush(stdout);
  return 0;
}