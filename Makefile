default:
	gcc ./src/main.c -g -o main -IC:/raylib/src -LC:/raylib/src -lraylib -lopengl32 -lgdi32 -lwinmm
	./main
