CC = gcc
CFLAGS = -Wall -g
TARGET = newshell

# Default target to build the program
all: $(TARGET)

# Rule to create the executable
$(TARGET): newshell.c
	$(CC) $(CFLAGS) -o $(TARGET) newshell.c

# Clean the compiled files
clean:
	rm -f $(TARGET) *.o

