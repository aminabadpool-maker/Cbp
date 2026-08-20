CC = gcc
CFLAGS = -Wall -O2
LIBS = -lcurl
TARGET = cbp
SRC = main.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LIBS)

clean:
	rm -f $(TARGET)
