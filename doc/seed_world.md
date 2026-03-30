# TinyStack MUD: Seed World Documentation

This document describes the initial state of the persistent MUD world, including the room layout, object inventory, and active TinyStack programs.

## World Map (4x4 Grid)

The world is arranged in a 4x4 coordinate system. Numbers below correspond to the Room Index.

```
+-------+-------+-------+-------+
|   0   |   1   |   2   |   3   |
| Peaks | Trail | Tower | Pass  |
+-------+-------+-------+-------+
|   4   |   5   |   6   |   7   |
| Woods |Square |Smithy | Row   |
+-------+-------+-------+-------+
|   8   |   9   |   10  |   11  |
| Path  | Road  | Field | Orchard|
+-------+-------+-------+-------+
|   12  |   13  |   14  |   15  |
| Grave | Gate  | River | Hut   |
+-------+-------+-------+-------+
```

---

## Room Catalog

### [0] Mystic Peaks (`mystic_peaks`)
*High, snow-capped peaks with air so thin it's hard to breathe.*
- **Exits**: south (4), east (1)
- **Objects**:
    - **Wand of Zapping** (`wand`): *A slender willow branch that crackles with blue sparks.*
        - **Program**: `sense_user "none" neq if "Zap! You feel a tingle from the wand, " sense_user concat say end`

### [1] North Trail (`north_trail`)
*A winding trail leading down from the mountains to the valley.*
- **Exits**: north (0), south (5), east (2)
- **Objects**:
    - **Smart Sign** (`sign`): *A wooden sign that seems to track travelers.*
        - **Program**: `load "visitors" push 1 add store "visitors" push "Travelers seen: " load "visitors" itoa concat say`

### [2] Old Watchtower (`watchtower`)
*A crumbling stone tower overlooking the entire village.*
- **Exits**: north (1), south (6), east (3), west (1)
- **Objects**:
    - **Weather Rooster** (`rooster`): *A spinning golden rooster atop the tower.*
        - **Program**: `push "The wind is " sense_weather concat say`

### [3] Eastern Pass (`eastern_pass`)
*A rocky pass leading to lands to the far east.*
- **Exits**: north (2), south (7), west (2)
- **Objects**: (None)

### [4] Whispering Woods (`whispering_woods`)
*Dark, dense woods where the wind sounds like voices.*
- **Exits**: north (0), south (8), east (5)
- **Objects**:
    - **pine tree** (`pine1`)
    - **wild bush** (`bush1`)

### [5] Village Square (`village_square`)
*A bustling stone square with a grand fountain in the middle.*
- **Exits**: north (1), south (9), east (6), west (4)
- **Objects**:
    - **Magic Fountain** (`fountain`): *A grand stone fountain with shimmering water.*
        - **Program**: `sense_weather push "The water looks " swap concat push " today." concat say 5 random_item say "shimmering calm crystal-clear rippling glowing" random_item say`
    - **Town Crier** (`crier`): *An energetic man in a red coat, ringing a bell.*
        - **Program**: `sense_time load "last_shout" neq if sense_time store "last_shout" push "Hear ye, hear ye! It is now the hour of " sense_time itoa concat say end`
    - **Traveling Bard** (`bard`): *A musician with a lute and a colorful cloak.*
        - **Program**: `sense_players "none" neq if sense_players foreach "Greetings, " swap concat "!" concat say end end sense_exits random_item mud_go`

### [6] Smithy (`smithy`)
*Heat emanates from the forge. Hammers ring on anvils.*
- **Exits**: north (2), south (10), east (7), west (5)
- **Objects**:
    - **Practice Dummy** (`dummy`): *A straw-filled dummy for combat practice.*
        - **Program**: `load "hits" push 1 add store "hits" push "Ouch! That's " load "hits" itoa concat push " hits so far!" concat say`

### [7] Merchant’s Row (`merchant_row`)
*Stalls and shops line this busy stone street.*
- **Exits**: north (3), south (11), west (6)
- **Objects**: (None)

### [8] Overgrown Path (`overgrown_path`)
*A path choked with vines and thorns, leading into the wilds.*
- **Exits**: north (4), south (12), east (9)
- **Objects**: (None)

### [9] Dusty Road (`dusty_road`)
*A dry, traveled road leading through the heart of the village.*
- **Exits**: north (5), south (13), east (10), west (8)
- **Objects**: (None)

### [10] Wheat Field (`wheat_field`)
*Golden wheat sways in the wind as far as the eye can see.*
- **Exits**: north (6), south (14), east (11), west (9)
- **Objects**:
    - **wheat sprout** (`wheat1`): *Managed by server growth logic.*

### [11] The Orchard (`orchard`)
*Rows of apple and cherry trees heavy with sweet fruit.*
- **Exits**: north (7), south (15), west (10)
- **Objects**:
    - **apple tree** (`apple_tree`)
    - **sprout** (`sprout1`): *Managed by server growth logic.*
    - **Chatty Parrot** (`parrot`): *A vibrant parrot watching intently.*
        - **Program**: `sense_say_id load "last_id" neq if sense_say_id store "last_id" sense_say "none" neq if sense_say "Squawk! " swap concat say end end`

### [12] Silent Graveyard (`graveyard`)
*An old, quiet place where history rests under grey stones.*
- **Exits**: north (8), east (13)
- **Objects**:
    - **Talking Crow** (`crow`): *A pitch-black crow perched on a headstone.*
        - **Program**: `push "Nevermore! Caw! Shiny! Silver! Bones!" random_item say`

### [13] South Gate (`south_gate`)
*The main entrance to the village, guarded by wooden gates.*
- **Exits**: north (9), east (14), west (12)
- **Objects**: (None)

### [14] Riverbank (`riverbank`)
*A peaceful bank where the river flows slowly to the south.*
- **Exits**: north (10), east (15), west (13)
- **Objects**: (None)

### [15] Fisherman’s Hut (`fisherman_hut`)
*A modest hut smells of salt and dried fish.*
- **Exits**: north (11), west (14)
- **Objects**: (None)
