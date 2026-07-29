CC = gcc
CFLAGS = -O2 -std=c99
LIBS = -lm

SRC = raytracer.c scene_parser.c obj_loader.c
OBJ = $(SRC:.c=.o)

raytracer: $(OBJ)
	$(CC) $(CFLAGS) -o raytracer $(OBJ) $(LIBS)

run: raytracer
	./raytracer $(FILE)

clean:
	rm -f *.o raytracer
