CC = gcc
CFLAGS = -g -IC:/raylib/src
LDFLAGS = -LC:/raylib/src -lraylib -lopengl32 -lgdi32 -lwinmm

SRC = ./src/main.c
OUT = main

default:
	$(CC) $(SRC) -o $(OUT) $(CFLAGS) $(LDFLAGS)
	./$(OUT)
