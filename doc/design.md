# TinyStack World Engine: Architectural Design

## Overview
TinyStack is a modular, C-based multi-user world engine featuring a stack-oriented scripting language (TinyStack), an event-driven persistence system, and autonomous AI integration.

---

## 1. World Server (`bin/world_server`)
The server serves as the central authority for world state and client synchronization.

### World Model & Topology
- **Rooms**: A structured 4x4 grid of 16 rooms, each with bi-directional exits.
- **Regions**: Highlands (North), Village (Central), Farmlands (South), and River/Ruins (East).
- **Global State**: Global `world_hour` (0-23 cycle) and `world_weather` (dynamic changes).
- **Objects**: Generic entities with persistent properties and a TinyStack program.
- **Players**: State-aware entities with name, role (Admin/Builder/Player), and location.
- **Notes**: Localized text fragments associated with specific rooms.

### Command & Update Engine
- **Autonomous Ticks**: The server executes a global `update_world` loop every second. 
- **Object Autonomy**: Every 10 seconds, objects with valid TinyStack programs execute them autonomously, allowing for "living" NPCs (e.g., Town Crier, Talking Crow).
- **Environment Logic**: Handle plant growth (sprouts to bushes) and time-based events.
- **Persistence**: Reconstructs world state from `world.log` using a deterministic event replay system.

---

## 2. TinyStack Scripting Language
A lightweight, Turing-complete RPN (Reverse Polish Notation) language embedded in the engine.

### Core Features
- **Polymorphic Unified Stack**: A single stack using a tagged union (`Value`) for both 32-bit integers and dynamically allocated strings.
- **Hardware-Agnostic Syntax**: Tokens are space-separated. Numbers and quoted strings are pushed automatically; all others are interpreted as commands or variables.
- **Control Flow**:
    - `if`-`else`-`end`: Pops a truth value and branches.
    - `while`-`end`: Evaluates the top stack value for truthiness and loops.
- **World Interaction**: Commands like `say`, `sense_held`, `store`, and `load` provide deep environmental awareness and persistence.
- **MUD Command Bridge**: A decoupled interface using function pointers (`mud_cmd_executor`) to call game logic and an `output_capture` buffer to push command feedback back onto the stack as strings.

---

## 3. Autonomous AI Client (`bin/ai_client`)
A persistent agent designed to navigate, perceive, and interact with the TinyStack world.

### Cognitive Architecture
- **Environment Perception**: Translates server output (room descriptions, object lists) into structured internal state.
- **Persistent Memory**: Maintains a revolving history of thoughts, actions, and environmental changes.
- **LLM Integration**: Uses an external bridge (ollama) to process perceptions and generate logical, goal-oriented commands.
- **Reasoning Loop**: A continuous cycle of: *Perception -> Thought -> Action -> Verification*.

---

## System Infrastructure

### Modular Build
The project uses a multi-target `Makefile` allowing shared code (`src/shared/`) to be linked into three distinct binaries:
- `bin/world_server`: The core environment.
- `bin/ai_client`: The autonomous participant.
- `bin/tinystack`: The standalone script debugger.

### Memory & Safety
The entire codebase utilizes dynamic memory allocation for strings and flexible array sizing (`#define` constants). Every major entity implements an `init`/`free` lifecycle, ensuring the server remains memory-leak free even during complex re-scripting and reconfiguration.
