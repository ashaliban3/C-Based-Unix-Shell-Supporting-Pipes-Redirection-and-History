/*-------------------------------------------------------------------------|
|    Oscar Montemayor                                                      |
|    Caleb Putman                                                          |
|    Asha Liban                                                            |
|    CSCE 3600.002 Principles of Systems Programming                       |
|    20 April 2025                                                         |
|                                                                          |
|    This is the main function and all of the required implementations     |
|    for the shell. It implements the ideas of  directory moving using     |
|    the 'cd' built-in command, a built-in 'exit' command, and a myhistory |
|    command.                                                              |
|                                                                          |
|    This code also implements I/O Redirection, Pipelining, and Signal     |
|    Processing.                                                           |
--------------------------------------------------------------------------*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>
#include <termios.h>


#define MAX_LINE 514        // 512 + '\n' + '\0'
#define HISTORY_SIZE 20     // History buffer size

char *history[HISTORY_SIZE];
int history_count = 0;      // total number of added commands
int history_start = 0;      // where the circular buffer starts

void prompt() {
    printf("mysh> ");
    fflush(stdout);
}

void trim_newline(char *str) {		//function to remove \n
    char *newline = strchr(str, '\n');
    if (newline) *newline = '\0';
}

int exitActivated = 0;

void run_command(char *command_line);
void parse_and_execute(char *line);
int is_builtin(char **args);
void execute_builtin(char **args);
void add_to_history(const char *line);
void run_pipeline(char *cmds[], int n);


        pid_t shell_pgid;
	  int shell_terminal = STDIN_FILENO;
	struct termios shell_tmodes;
	int shell_terminal;

	int main(int argc, char *argv[]) {
	
       shell_pgid = getpid();

//	tcsetpgrp(STDIN_FILENO, shell_pgid);



	signal(SIGINT, SIG_IGN);    // Ignore Ctrl-C in shell
	signal(SIGTSTP, SIG_IGN);   // Ignore Ctrl-Z in shell


	shell_terminal = STDIN_FILENO;
	// Put shell in its own process group
	if (setpgid(shell_pgid, shell_pgid) < 0) {
    perror("Couldn't put shell in its own process group");
    exit(1);}

    FILE *input = stdin;
    int batch_mode = 0;

    // Handle incorrect number of arguments
    if (argc > 2) {
        fprintf(stderr, "Usage: newshell [batchFile]\n");
        exit(1);
    }

    // Batch mode: open file
    if (argc == 2) {
        input = fopen(argv[1], "r");
        if (!input) {
            fprintf(stderr, "Error: Cannot open file %s\n", argv[1]);
            exit(1);
        }
        batch_mode = 1;
    }

    char line[MAX_LINE];
    while (1) {
        if (!batch_mode) prompt();

        if (fgets(line, MAX_LINE, input) == NULL) break;  // EOF or error

        if (batch_mode) {
            printf("%s", line);  // Echo batch line
        }

        // Long line handling
        if (strlen(line) >= MAX_LINE - 1) {
            fprintf(stderr, "Error: Command line too long.\n");
            continue;
        }

        parse_and_execute(line);
    }

    if (batch_mode) fclose(input);
    return 0;
	
}

void parse_and_execute(char *line) {
    trim_newline(line);                 // remove trailing newline
    add_to_history(line);               // save command to history

    // Temporary storage for commands
    char *commands[100]; // You can increase size as needed
    int num_commands = 0;
    int exitFound = 0;

    // Split and collect commands
    char *command;
    while ((command = strsep(&line, ";")) != NULL) {
        while (*command == ' ' || *command == '\t') command++;  // trim leading whitespace
        if (*command == '\0') continue;

        char *command_copy = strdup(command);
        if (!command_copy) {
            perror("strdup");
            exit(1);
        }

        if (strncmp(command_copy, "exit", 4) == 0 && 
            (command_copy[4] == '\0' || command_copy[4] == ' ')) {
            // It's an "exit" command, maybe with args
            free(command_copy);
            exitFound = 1;
            continue;
        }

        commands[num_commands++] = command_copy;
    }

    // Run all non-exit commands
    for (int i = 0; i < num_commands; i++) {
        printf("Executing command: [%s]\n", commands[i]);
	
        run_command(commands[i]);

        free(commands[i]);
	
 
    }

    // Execute "exit" last if it was found
    if (exitFound) {
        printf("Executing command: [exit]\n");
        exit(0);
    }
}


void run_command(char *command_line) {
    // Ignore empty/whitespace-only commands
   while (*command_line == ' ' || *command_line == '\t') command_line++;

    char *end = command_line + strlen(command_line) - 1;

	int bg_flag = 0;
	bg_flag = bg_flag +1;
	bg_flag = bg_flag-1;
 if (*end == '&') {
        bg_flag = 1;
        *end = '\0';  // Remove '&' from command
        // Trim whitespace again
        while (end > command_line && (*(end - 1) == ' ' || *(end - 1) == '\t')) {
            *(--end) = '\0';
        }
    }
    if (*command_line == '\0') return;

    // Detect and split by '|'
    if (strchr(command_line, '|')) {
        char *pipe_cmds[3];
        int count = 0;

        char *token = strtok(command_line, "|");
        while (token && count < 3) {
            while (*token == ' ') token++; // trim leading space
            pipe_cmds[count++] = token;
            token = strtok(NULL, "|");
        }

        if (token != NULL) {
            fprintf(stderr, "Error: Too many pipes (only 2 max).\n");
            return;
        }

        run_pipeline(pipe_cmds, count);
        return;
    }

    // Redirection file names
    char *infile = NULL, *outfile = NULL;

    // Handle redirection parsing
    char *redir_token;
    char *redir_command = strtok(command_line, "<>");
    char *command_copy = strdup(redir_command);  // To keep original for parsing args
    while ((redir_token = strtok(NULL, "<>"))) {
        // Figure out if it was input or output redirection
        char *ptr = redir_token;
        while (*ptr == ' ') ptr++;  // trim leading spaces

        if (command_line[strcspn(command_line, "<>")] == '<') {
            infile = ptr;
        } else {
            outfile = ptr;
        }
        command_line = redir_token + strlen(redir_token);  // Move to next part
    }

    // Tokenize arguments
    char *args[100];
    int argc = 0;
    char *token = strtok(command_copy, " ");
    while (token) {
        args[argc++] = token;
        token = strtok(NULL, " ");
    }
    args[argc] = NULL;
//	int bg_flag = 0;
    if (argc == 0) {
        free(command_copy);
        return;
    }

	
    // Handle built-ins (no redirection)
    if (is_builtin(args)) {
        execute_builtin(args);
        free(command_copy);
        return;
    }

	if (args[argc - 1][0] == '&') {
    bg_flag = 1;  // It's a background process
    args[argc - 1] = NULL;  // Remove '&' from arguments
	}

    // External command
//	printf("DEBUG: About to fork\n");

    pid_t pid = fork();
//	printf("DEBUG: Fork returned pid = %d\n", pid);

    if (pid < 0) {
        perror("fork");
    } else if (pid == 0) {
        // CHILD process
//	    printf("DEBUG: In child process (pid = %d)\n", getpid());


        if (setpgid(0, 0) == -1) {
            perror("setpgid (child)");
        } else {
  //          printf("DEBUG: Setpgid called in child\n");
        }

        // Take terminal control
        if (tcsetpgrp(STDIN_FILENO, getpid()) == -1) {
            perror("tcsetpgrp (child)");
        } else {
    //        printf("DEBUG: tcsetpgrp in child set\n");
        }


        // Restore default signal handling in child
	signal(SIGINT, SIG_DFL);    // Ignore Ctrl-C
	signal(SIGTSTP, SIG_DFL);   // Ignore Ctrl-Z


  
 // Set terminal control to this child process group

      if (infile) {
            int in_fd = open(infile, O_RDONLY);
            if (in_fd < 0) {
                perror("open input");
                exit(1);
            }
            dup2(in_fd, STDIN_FILENO);
            close(in_fd);
        }

        if (outfile) {
            int out_fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (out_fd < 0) {
                perror("open output");
                exit(1);
            }
            dup2(out_fd, STDOUT_FILENO);
            close(out_fd);
        }

        execvp(args[0], args);
        fprintf(stderr, "Error: Command not found: %s\n", args[0]);
        exit(1);
    } else 
	{//int status1;
	//    printf("DEBUG: In parent (shell), child pid = %d\n", pid);


	        // Parent sets child's process group
        if (setpgid(pid, pid) == -1) {
            perror("setpgid (parent)");
        } else {
      //      printf("DEBUG: Setpgid in parent for child pid = %d\n", pid);
        }

        // Ignore job-control signals temporarily
        signal(SIGTTOU, SIG_IGN);
        signal(SIGTTIN, SIG_IGN);
        signal(SIGTSTP, SIG_IGN);

        // Give terminal control to child
        if (tcsetpgrp(STDIN_FILENO, pid) == -1) {
            perror("tcsetpgrp (parent to child)");
        } else {
            //printf("DEBUG: tcsetpgrp - giving terminal to child\n");
        }

        // Wait for child to finish or stop
        int status;
        if (waitpid(pid, &status, WUNTRACED) == -1) {
            perror("waitpid");
        } else {
          //  printf("DEBUG: waitpid returned, status = %d\n", status);
        }

        // Regain terminal control
        if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
            perror("tcsetpgrp (regain)");
        } else {
           // printf("DEBUG: Regaining terminal control\n");
        }

        // Restore signals
        signal(SIGTTOU, SIG_DFL);
        signal(SIGTTIN, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
   
    }

    free(command_copy);
}




void run_pipeline(char *cmds[], int n) {
    int pipes[2][2]; // enough for 2 pipes max
    pid_t pids[3];

    for (int i = 0; i < n; i++) {
        if (i < n - 1) {
            if (pipe(pipes[i % 2]) == -1) {
                perror("pipe");
                return;
            }
        }

        pids[i] = fork();
        if (pids[i] == 0) {
            // CHILD process

            // If not first, read from previous pipe
            if (i > 0) {
                dup2(pipes[(i + 1) % 2][0], STDIN_FILENO);
            }

            // If not last, write to current pipe
            if (i < n - 1) {
                dup2(pipes[i % 2][1], STDOUT_FILENO);
            }

            // Close all pipe fds
            for (int j = 0; j < 2; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            // Parse command and run
            char *args[100];
            int argc = 0;
            char *token = strtok(cmds[i], " ");
            while (token) {
                args[argc++] = token;
                token = strtok(NULL, " ");
            }
            args[argc] = NULL;

            execvp(args[0], args);
            fprintf(stderr, "Error: Command not found: %s\n", args[0]);
            exit(1);
        }

        // PARENT process: close write end of the last pipe
        if (i > 0) {
            close(pipes[(i + 1) % 2][0]);
            close(pipes[(i + 1) % 2][1]);
        }
    }

    // Wait for all
    for (int i = 0; i < n; i++) {
        waitpid(pids[i], NULL, 0);
    }
}


// Stub function: replace with actual implementation
int is_builtin(char **args) {
    if (strcmp(args[0], "exit") == 0) return 1;
    if (strcmp(args[0], "cd") == 0) return 1;
    if (strcmp(args[0], "path") == 0) return 1;
    if (strcmp(args[0], "myhistory") == 0) return 1;
    if (strcmp(args[0], "alias") == 0) return 1;
    return 0;
}

// Stub function: expand with logic for each built-in
void execute_builtin(char **args) {
    if (strcmp(args[0], "exit") == 0) {
        exit(0);  // Will be refined to allow delayed exit
    } else if (strcmp(args[0], "cd") == 0) {
        //Impementation of 'cd'
        const char *path = args[1];
        if (!path) {
            path = getenv("HOME");
        }
        if (chdir(path) != 0) {
            perror("cd");
        }
    } else if (strcmp(args[0], "path") == 0) {
        // Placeholder for 'path'
    } else if (strcmp(args[0], "myhistory") == 0) {
        if (args[1] == NULL) {
	// Just print history
            for (int i = 0; i < history_count; ++i) {
                int idx = (history_start + i) % HISTORY_SIZE;
                printf("%d %s\n", i + 1, history[idx]);
            }
        } else if (strcmp(args[1], "-c") == 0) {
            for (int i = 0; i < history_count; ++i) {
                int idx = (history_start + i) % HISTORY_SIZE;
                free(history[idx]);
                history[idx] = NULL;
            }
            history_count = 0;
            history_start = 0;
        } else if (strcmp(args[1], "-e") == 0 && args[2]) {
            int num = atoi(args[2]);
            if (num < 1 || num > history_count) {
                fprintf(stderr, "Error: Invalid history index.\n");
                return;
            }
            int idx = (history_start + num - 1) % HISTORY_SIZE;
            parse_and_execute(history[idx]);
        } else {
            fprintf(stderr, "Error: Invalid myhistory usage.\n");
        }
    } else if (strcmp(args[0], "alias") == 0) {
        // Placeholder for 'alias'
    }
}

void add_to_history(const char *line) {
    // Avoid saving empty lines or history executions
    if (!line || strlen(line) == 0 || strncmp(line, "myhistory -e", 12) == 0) return;

    int index = (history_start + history_count) % HISTORY_SIZE;

    if (history_count == HISTORY_SIZE) {
        free(history[history_start]);
        history_start = (history_start + 1) % HISTORY_SIZE;
    } else {
        history_count++;
    }

    history[index] = strdup(line);
}
