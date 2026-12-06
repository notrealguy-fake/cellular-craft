# Cellular Craft - Minecraft 26.3 Java Edition Client

A from-scratch C11 implementation of a Minecraft Java Edition 26.3 (Protocol 777) client.

## 🎮 Features Implemented

### Network Protocol (Protocol 777)
- **Handshaking** → **Status** / **Login** → **Configuration** → **Play**
- Offline/cracked authentication (UUID v3 via MD5)
- Full packet codec (256 packets across 5 states)
- zlib compression with configurable threshold
- Length-prefixed VarInt framing

### Screens (Complete UI Flow)
| Screen | Features |
|--------|----------|
| **Title** | Live 3D rotating voxel world, bouncing logo, splash texts, button stack |
| **Multiplayer** | Server list with ping/MOTD, direct connect, add/edit servers |
| **Connecting** | Phase-based (Resolving→Handshake→Login→Config→Play) with progress |
| **Disconnect** | Full JSON reason rendering (formatting, click/hover events) |
| **Account Manager** | Cracked account switcher with UUID persistence |

### UI System
- **Font**: 8x8 bitmap, § codes (§0-§f colors, §l bold, §o italic, §n underline, §m strikethrough, §k obfuscated)
- **Widgets**: Button (stone/slate/green/red/small), Label, TextBox, Panel, Slider, Checkbox, ScrollPanel
- **GUI Scale**: Auto 1x/2x/3x/4x based on resolution
- **Backgrounds**: Tiled dirt/deep slate/stone with animation

### Network Stack
- **TCP**: Non-blocking sockets, VarInt/VarLong encoding
- **Compression**: zlib with configurable threshold (default 256)
- **Offline Auth**: UUID v3 (MD5 of "OfflinePlayer:<username>")
- **Account Store**: Persistent `accounts.db` with active account tracking

### Assets (Extracted from 26.3.jar)
| Type | Count | Location |
|------|-------|----------|
| Block Textures | 1,300 | `assets/textures/block/` |
| Item Textures | 831 | `assets/textures/item/` |
| Block Sounds | 593 | `assets/sounds/block/` |
| Item Sounds | 251 | `assets/sounds/item/` |
| Entity Sounds | 158 | `assets/sounds/entity/` |
| Ambient/Music | 238 | `assets/sounds/ambient/` |

### Test Coverage
- Protocol round-trip + fuzz tests
- Mock server integration (full handshake/login/config/play)
- Font rendering + JSON text parsing
- UI widgets + GUI scale math
- World generation + physics

---

## Quick Start

### Prerequisites
- **Windows**: Visual Studio 2022 Build Tools (Desktop development with C++)
- **Linux**: `gcc`, `cmake`, `ninja`, `libglfw3-dev`, `libgl1-mesa-dev`, `zlib1g-dev`

### Build
```bash
# Windows (MSVC)
cmake -B build -DCMAKE_BUILD_TYPE=Debug -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug

# Linux (MinGW cross-compile)
cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-toolchain.cmake
cmake --build build

# Run tests
ctest --test-dir build --output-on-failure
```

### CI/CD
- **GitLab CI**: `.gitlab-ci.yml` (Windows MSVC + Linux MinGW + Linux native)
- **Artifacts**: Executables, test reports, release packages

## Architecture

```
src/
├── main.c                 # Entry point
├── app.c/h                # App lifecycle
├── main.c                 # Entry point
├── protocol.c/h           # Protocol 777 codec
├── protocol_26_3.c/h      # Protocol 777 specific packets
├── net_socket.c/h         # TCP + VarInt + compression
├── bg_world.c/h           # Title screen 3D world
├── screens.c/h            # All screens (title, multiplayer, etc.)
├── ui.c/h                 # Widget system
├── font.c/h               # 8x8 bitmap font + § codes
├── json_text.c/h          # JSON text component parser
├── raycast.c/h            | Voxel DDA raycasting
├── physics.c/h            | AABB collision, gravity, jump
├── shader.c/h             | Block shader (texture array, fog, sun)
├── renderer.c/h           | Chunk rendering
├── mesh.c/h               | Greedy meshing
├── world.c/h              | Chunk storage, generation
├── mesh.c/h               | Greedy meshing
├── account.c/h            | Offline UUID + account store
├── bytebuf.c/h            | VarInt/VarLong/string/UUID
├── net_socket.c/h         | TCP + compression
├── protocol.c/h           # Generic protocol
├── protocol_26_3.c/h      # Protocol 777 packets
├── account.c/h            | Account store + offline UUID
├── raycast.c/h            | Voxel DDA
├── physics.c/h            | AABB collision, gravity
├── mesh.c/h               | Greedy meshing
├── world.c/h              | Chunk storage/generation
├── renderer.c/h           | Chunk rendering pipeline
├── shader.c/h             | Block shader (array texture, fog, sun)
├── texture_atlas.c/h      | Texture array upload
├── raycast.c/h            | Voxel DDA
├── physics.c/h            | AABB, gravity, jump
├── account.c/h            | Offline UUID + account store
├── bytebuf.c/h            | VarInt/VarLong/string/UUID
├── net_socket.c/h         | TCP + VarInt + compression
├── app.c/h                # App lifecycle
├── main.c                 # Entry point
```

## Assets

Run once to extract from your Minecraft 26.3 installation:
```bash
python extract_assets.py
```
Extracts 2,131 textures + 1,240 sounds from your local `26.3.jar` and asset index.

## License
MIT License - See LICENSE file

## Credits
- Protocol specs from [Minecraft Wiki](https://minecraft.wiki/w/Java_Edition_protocol/Packets)
- PrismarineJS/minecraft-data for packet definitions
- go-mclib for protocol reference
- stb_image for texture loading