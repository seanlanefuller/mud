# TinyStack Language Reference

TinyStack is a lightweight, stack-oriented programming language designed for defining interactive behaviors for objects and autonomous agents within the TinyStack MUD world.

## Overview
TinyStack follows a postfix (Reverse Polish) notation. Programs consist of a series of tokens (commands, numbers, or strings) that manipulate a single **Polymorphic Unified Stack**.

### Key Concepts
- **Unified Stack**: A single stack that can hold both 32-bit integers and dynamically allocated strings. The type is tracked automatically.
- **Truthiness**: Any non-zero integer is `True`. For strings, any non-empty string that is not `"0"` is `True`.
- **Postfix Syntax**: Arguments are pushed onto the stack before the command that operates on them.
- **Comments**: Any token starting with `#` causes the interpreter to skip to the end of the line.

---

## Data Types
### Integers
Any token that is a valid integer (e.g., `5`, `-42`) is automatically pushed onto the stack.
### Strings
Tokens enclosed in double quotes (e.g., `"Hello"`) are pushed onto the stack as strings. Undefined tokens (not commands or numbers) are also pushed as strings.

---

## Core Commands

### Stack Manipulation
- `push <val>`: Explicitly pushes a value (redundant but useful for clarity).
- `drop`: Removes the top item from the stack.
- `dup`: Duplicates the top item.
- `peek`: Pushes a copy of the top item.
- `swap`: Swaps the top two items.
- `dropn <n>`: Pops `n` items from the stack.

### Arithmetic
Operate on the numeric stack:
- `add`: `[a, b] -> [a+b]`
- `sub`: `[a, b] -> [a-b]`
- `mul`: `[a, b] -> [a*b]`
- `div`: `[a, b] -> [a/b]` (Error on division by zero)
- `sqrt`: `[a] -> [sqrt(a)]` (Integer square root)
- `pow`: `[base, exponent] -> [base^exponent]` (Integer power)
- `abs`: `[a] -> [abs(a)]` (Absolute value)
- `seed`: Pops an integer and uses it as the random seed (`srand`).
- `rand`: Pops a max value `N` and pushes a random integer between `0` and `N-1`.

### Comparisons & Logic
- `eq`: Checks if the top two items are equal. Returns `1` if true, `0` otherwise.
- `gt` / `lt`: Greater than / Less than (numeric only).
- `contains`: Checks if the second string contains the top string.
- `isint` / `isstr`: Pushes `1` if the top item matches the type, `0` otherwise.

### Stochastic & Selection
- `seed`: Pops an integer and uses it as the random seed (`srand`).
- `rand`: Pops a max value `N` and pushes a random integer between `0` and `N-1`.
- `random_item`: Pops a space-separated string (e.g., `"apple banana cherry"`) and pushes one random element from it.

### Conversions
- `atoi`: Pops a string and pushes its integer equivalent.
- `itoa`: Pops an integer and pushes its string representation.

### String Operations
- `concat`: `[str1, str2] -> [str1+str2]` (Concatenates the top two strings)
- `substr` / `substring`: `[str, start, length] -> [substring]` (Pops string, then start index, then length)
- `length`: Pushes the length of the top string onto the numeric stack.

### Program Parameters
When executing a program via `use <object> <param1> <param2> ...`:
- Each parameter is pushed onto the object's **string stack** before the program starts.
- Parameters are also accessible via the `arg <n>` keyword (e.g., `arg 0` for the first parameter).
- `argc` pushes the total number of arguments onto the numeric stack.

---

## Control Flow
### Conditionals
- `if ... [else ...] end`: 
  Pops the top value. If non-zero (or non-empty string), executes the `if` block. Otherwise, executes the optional `else` block.
### Loops
- `while ... end`: 
  Checks the top value of the stack (without popping it). If true, executes the body and returns to the `while` start.
- `foreach ... end`:
  Pops a space-separated string and iterates over each item, pushing it onto the stack for each loop.

---

## World & Environment

### Sensing
These instructions query the world state and push the result onto the stack.
- `sense_location`: Current room name (string).
- `sense_description`: Current room description (string).
- `sense_exits`: Space-separated list of exits (e.g., `"north south east"`).
- `sense_objects`: Space-separated list of object names in the room.
- `sense_players`: Space-separated list of player names in the room.
- `sense_say`: The most recent string said in the room (e.g., `"Hello"`).
- `sense_say_id`: An integer ID that increments with each thing said.
- `sense_notes`: Formatted string of all notes in the room.
- `sense_time`: The current world hour (0-23 integer).
- `sense_weather`: The current weather condition (e.g., `"sunny"`, `"rainy"`).
- `sense_held`: Pushes `1` if the object is being carried by a player, `0` otherwise.
- `sense_user`: Pushes the name of the player currently using the object (e.g., via the `use` command). If the execution is an autonomous background tick, it pushes `"none"`.

### Interaction
- `say`: Pops a string and broadcasts it to the current room as `[OBJECT Name] says: ...`.
- `print`: Pops and prints the top item to the server logs.

### Persistence
- `store <var>`: Saves the top value into the object's memory under key `<var>`.
- `load <var>`: Pushes the value stored under `<var>` onto the stack.

### Autonomous Behavior (Ticks)
The server executes an object's program every 10 seconds if it contains code. This allows for persistent NPCs (Non-Player Characters) that can:
- React to time changes (e.g., a Town Crier announcing the hour).
- React to weather (e.g., a Fountain changing its description).
- Maintain internal counters (e.g., a Sign tracking visitors).

### MUD Bridge (Builder Only)
- `mud_look`, `mud_go`, `mud_take`, `mud_drop`, `mud_inventory`, `mud_cmd`.

---

## Standalone Interpreter
The `tinystack` tool allows running programs from `.stack` files:
```bash
./bin/tinystack my_program.stack
```
### Verbose Mode
Use `-v` or `--verbose` to see a step-by-step trace of execution:
```bash
./bin/tinystack -v my_program.stack
```
### Shebang Support
You can make TinyStack files executable by adding this line at the top:
```stack
#!/path/to/bin/tinystack
```
### Interaction Patterns

To create an object that **only reacts when used** (and does nothing during background ticks), use the following pattern:

```tinystack
# Check if a real user is interacting
sense_user "none" neq if
    "Zap! You used me." say
end
```

To create an object that **reacts differently** when used:

```tinystack
sense_user "none" eq if
    # Background autonomous behavior
    "The wand glows faintly..." say
else
    # Direct player interaction
    "ZAP! The wand sparks in your hand!" say
end
```
