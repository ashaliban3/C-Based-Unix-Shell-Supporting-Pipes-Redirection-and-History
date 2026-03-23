
**CSCE 3600.002 Systems Programming - Major Programming Assignment 2**

**Group Members:**

    - Oscar Montemayor
    - Caleb Putman
    - Asha Liban

**Organization of the Project:**

    - Oscar Montemayor -> responsible for Pipelining and myHistory commands
    - Caleb Putman -> responsible for 'cd' command and I/O Redirection
    - Asha Liban -> responsible for 'exit'(on hold until other processes complete)
        i.e.
            + prompt> exit
            + prompt> exit; cat file1 
            + prompt> cat file1; exit

        and Signal Handling (child blocks all except SIGTSTP(Signal Terminal Stop));
        Implement terminal control transfer to child process, 
        Add process group management for background processes, 
        Fix shell suspension issue and improve process handling
        i.e.
            1. Run sleep 10 in your shell.
            2. Press Ctrl-C → it should terminate sleep but keep the shell alive.


**Known Bugs or Issues:**

    - No known bugs

**Instructions to Run:**

    1. Compile the program using the Makefile by running make.
    2. Run the compiled program using ./major2.
    3. Follow the on-screen prompts to select an operation and provide input.
    4. To clean the project, run make clean.
