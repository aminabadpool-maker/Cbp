CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror
LIBS = -lcurl
TARGET = cbp
SRC = main.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LIBS)

asan: $(SRC)
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined $(SRC) -o $(TARGET)_asan $(LIBS)

clean:
	rm -f $(TARGET) $(TARGET)_asan
