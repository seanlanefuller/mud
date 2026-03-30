CC = gcc
CFLAGS = -Iinc -Wall -Wextra -g

# Shared objects
SHARED_SRC = src/shared/parser.c src/shared/tinystack_core.c
SHARED_OBJ = build/parser.o build/tinystack_core.o

# World Server
SERVER_SRC = src/main.c src/world.c src/object.c src/commands.c src/log.c
SERVER_OBJ = $(patsubst src/%.c,build/%.o,$(SERVER_SRC)) $(SHARED_OBJ)

# AI Client
CLIENT_SRC = src/ai_client.c
CLIENT_OBJ = build/ai_client.o

# Standalone TinyStack Interpreter
INTERPRETER_SRC = src/tinystack/main.c
INTERPRETER_OBJ = build/tinystack_main.o $(SHARED_OBJ)

TARGET_SERVER = bin/world_server
TARGET_CLIENT = bin/ai_client
TARGET_INTERPRETER = bin/tinystack

all: $(TARGET_SERVER) $(TARGET_CLIENT) $(TARGET_INTERPRETER)

$(TARGET_SERVER): $(SERVER_OBJ)
	mkdir -p bin
	$(CC) $(SERVER_OBJ) -o $(TARGET_SERVER) -lm

$(TARGET_CLIENT): $(CLIENT_OBJ)
	mkdir -p bin
	$(CC) $(CLIENT_OBJ) -o $(TARGET_CLIENT)

$(TARGET_INTERPRETER): $(INTERPRETER_OBJ)
	mkdir -p bin
	$(CC) $(INTERPRETER_OBJ) -o $(TARGET_INTERPRETER) -lm

# Pattern rules
build/%.o: src/%.c
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: src/shared/%.c
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/tinystack_main.o: src/tinystack/main.c
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build/*.o $(TARGET_SERVER) $(TARGET_CLIENT) $(TARGET_INTERPRETER)
