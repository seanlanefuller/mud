# Mud: A Modern World Server and AI Client

Mud is a Multi-User Dungeon (MUD) world server built in C, featuring an AI-driven client and a standalone interpreter called **TinyStack**. This project combines classic MUD mechanics with modern AI integration using Ollama.

## Features

- **World Server**: A robust server managing world objects, spatial logic, and player interactions.
- **AI Client**: A specialized client that bridges MUD interactions with AI models via Ollama.
- **TinyStack**: A standalone stack-based language interpreter used for scripting and command parsing.
- **Extensible Commands**: A flexible command system for world interaction.

## Project Structure

- `inc/`: Header files defining core data structures and functions.
- `src/`: Core implementation of the world server and AI client.
  - `src/shared/`: Shared logic for parsing and stack operations.
  - `src/tinystack/`: Implementation of the TinyStack interpreter.
- `bin/`: Compiled binaries.
- `build/`: Intermediate object files.
- `doc/`: Project documentation.
- `test/`: Unit and integration tests.

## Prerequisites

- **GCC**: C compiler.
- **Make**: Build utility.
- **Ollama** (optional, for AI client): Required to run the AI-driven client.

## Getting Started

### Building the Project

To compile all targets (server, client, and interpreter), run:

```bash
make
```

### Running the World Server

```bash
./run_server.sh
```

### Running the AI Client

The AI client requires Ollama to be running. Use the provided bridge script:

```bash
./run_client.sh
```

### Using TinyStack

You can run the standalone TinyStack interpreter:

```bash
./bin/tinystack
```

## Logging

The project maintains several logs for debugging and world state tracking:
- `server.log`: General server activity.
- `world.log`: Detailed world events and interactions.

## License

This project is licensed under the MIT License - see the [LICENSE.md](LICENSE.md) file for details.
