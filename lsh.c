/*
 * Main source code file for lsh shell program
 *
 * You are free to add functions to this file.
 * If you want to add functions in a separate file(s)
 * you will need to modify the CMakeLists.txt to compile
 * your additional file(s).
 *
 * Add appropriate comments in your code to make it
 * easier for us while grading your assignment.
 *
 * Using assert statements in your code is a great way to catch errors early and make debugging easier.
 * Think of them as mini self-checks that ensure your program behaves as expected.
 * By setting up these guardrails, you're creating a more robust and maintainable solution.
 * So go ahead, sprinkle some asserts in your code; they're your friends in disguise!
 *
 * All the best!
 */
#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <sys/wait.h>
#include <assert.h>
#include <fcntl.h>
#include <signal.h>
// The <unistd.h> header is your gateway to the OS's process management facilities.
#include <unistd.h>

#include "parse.h"

#define WRITE_END 1
#define READ_END 0

static void print_cmd(Command *cmd);
static void print_pgm(Pgm *p);
void stripwhite(char *);
Pgm* reverse(Pgm *head);

void sigchld_handler() {
    while (waitpid(-1, NULL, WNOHANG) > 0) {
    }
}

int main(void)
{
  signal(SIGCHLD, sigchld_handler);
  signal(SIGINT, SIG_IGN); /* presses Ctrl + C, the SIGINT signal is sent, ignore it */
  for (;;)
  {
    char *line;
    line = readline("> "); /*Using ">" as a prompt*/
    
    // Ctrl+D means readline return NULL
    if (line == NULL){
      printf("exit\n");
      break;
    }


    // Remove leading and trailing whitespace from the line
    stripwhite(line);

    // If stripped line not blank
    if (*line)
    {
      add_history(line);

      Command cmd;
      if (parse(line, &cmd) == 1)
      {
        // A built-in function exit
        if (strcmp(cmd.pgm->pgmlist[0], "exit") == 0) {
          break;
        }

        // A built-in function cd
        else if (strcmp(cmd.pgm->pgmlist[0], "cd") == 0) {   
          if (cmd.pgm->pgmlist[1] != NULL) {  /* To prevent the user just type cd and hits enter */
            if (chdir(cmd.pgm->pgmlist[1]) == -1) { /* Error occured */
              fprintf(stderr, "Change directory failed.");
            }
          } else{
            if (chdir(getenv("HOME")) == -1) {
              fprintf(stderr, "cd to HOME failed.");
            }
          }
        }
        
        else{ /* Handle external command*/
          // Handle pipe
          cmd.pgm = reverse(cmd.pgm);
          Pgm *current_pgm = cmd.pgm; /* Reverse the list! */
          int input_fd = 0; /* An indicator of the input's source. Initialization: stdin 0 */
          pid_t last_pid = -1;
          
          while (current_pgm != NULL){
            int my_pipe[2];

            if (pipe(my_pipe) == -1) { /* Pipe error occured.*/
              fprintf(stderr, "Pipe failed.");
            }

            pid_t pid;
            // Fork a child process
            pid = fork();
            
            if (pid < 0) {  /* Error occurred */
              fprintf(stderr, "Fork failed.");
              return 1;
            } else if (pid == 0) {  /* Child process */
              // If press Ctrl-C in the child process, then the default handler terminates the process. 
              if (cmd.background == 0){
                signal(SIGINT, SIG_DFL);
              }

              // Input Redirection <
              if (input_fd == 0 && cmd.rstdin != NULL){
                int fd_in = open(cmd.rstdin, O_RDONLY);
                dup2(fd_in, 0);
                close(fd_in);
              }

              // Output Redirection >
              if (current_pgm->next == NULL && cmd.rstdout != NULL){
                int fd_out = open(cmd.rstdout, O_WRONLY | O_TRUNC | O_CREAT, 0644);
                dup2(fd_out, 1);
                close(fd_out);
              }
              // Input
              // If it is the first command, input_fd should be 0, we do no need to change the input
              if (input_fd != 0) {
                  dup2(input_fd, 0);
                  close(input_fd);
              }

              // Output
              if (current_pgm->next != NULL) {
                  dup2(my_pipe[WRITE_END], 1);
              }
              close(my_pipe[READ_END]);
              close(my_pipe[WRITE_END]);
              
              execvp(current_pgm->pgmlist[0], current_pgm->pgmlist);
              }else {  /* Parent process */                
                last_pid = pid;
                close(my_pipe[WRITE_END]); /* Parent never use Wirte*/
                if (input_fd != 0) {
                  close(input_fd);
                }
                input_fd = my_pipe[READ_END];
              }       
              current_pgm = current_pgm->next;
          }
          
          // Background excution
          if (cmd.background == 1){
            printf("Process running in background with PID: %d\n", last_pid);
          } else {
            if (last_pid > 0) {
              waitpid(last_pid, NULL, 0);
            }
          }

          // Just prints cmd
          print_cmd(&cmd); 
        }

      }
      else
      {
        printf("Parse ERROR\n");
      }
    }

    // Clear memory
    free(line);
  }

  return 0;
}

// To reverse the pgm Link list
Pgm * reverse(Pgm *head){
  Pgm *cur_p = head;
  Pgm *pre_p = NULL;
  
  while (cur_p != NULL) {
    Pgm *next_p = cur_p->next;
    cur_p->next = pre_p;
    pre_p = cur_p;
    cur_p = next_p;
  }

  return pre_p;
}

/*
 * Print a Command structure as returned by parse on stdout.
 *
 * Helper function, no need to change. Might be useful to study as inspiration.
 */
static void print_cmd(Command *cmd_list)
{
  printf("------------------------------\n");
  printf("Parse OK\n");
  printf("stdin:      %s\n", cmd_list->rstdin ? cmd_list->rstdin : "<none>");
  printf("stdout:     %s\n", cmd_list->rstdout ? cmd_list->rstdout : "<none>");
  printf("background: %s\n", cmd_list->background ? "true" : "false");
  printf("Pgms:\n");
  print_pgm(cmd_list->pgm);
  printf("------------------------------\n");
}

/* Print a (linked) list of Pgm:s.
 *
 * Helper function, no need to change. Might be useful to study as inpsiration.
 */
static void print_pgm(Pgm *p)
{
  if (p == NULL)
  {
    return;
  }
  else
  {
    char **pl = p->pgmlist;

    /* The list is in reversed order so print
     * it reversed to get right
     */
    print_pgm(p->next);
    printf("            * [ ");
    while (*pl)
    {
      printf("%s ", *pl++);
    }
    printf("]\n");
  }
}


/* Strip whitespace from the start and end of a string.
 *
 * Helper function, no need to change.
 */
void stripwhite(char *string)
{
  size_t i = 0;

  while (isspace(string[i]))
  {
    i++;
  }

  if (i)
  {
    memmove(string, string + i, strlen(string + i) + 1);
  }

  i = strlen(string) - 1;
  while (i > 0 && isspace(string[i]))
  {
    i--;
  }

  string[++i] = '\0';
}
