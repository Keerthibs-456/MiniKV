# MiniKV — Persistent In-Memory Key-Value Store

MiniKV is a command-line key-value storage engine written in C. It combines a hash table using separate chaining with a doubly linked list to implement LRU (Least Recently Used) eviction. Entries can have a TTL (time-to-live), and regular entries can be saved to and restored from a local file.

## Features

- **SET / GET / DELETE** operations for key-value entries
- **Hash table with separate chaining** for key lookup
- **LRU eviction** when the cache reaches its capacity
- **TTL expiry** with automatic cleanup of expired entries
- **File persistence** through `minikv.db`
- **Cache statistics:** hits, misses, evictions and expired entries
- **OTP demonstration:** temporary OTP entries expire after 120 seconds and are excluded from persistence

## Data structures

| Component | Purpose |
|---|---|
| Hash table | Maps keys to bucket chains for lookup |
| Separate chaining | Handles hash collisions |
| Doubly linked list | Maintains most-recently-used to least-recently-used order |
| Node | Stores key, value, expiry timestamp and links |

The head of the LRU list is the most recently used entry. The tail is the least recently used entry and is selected for eviction.

## Project structure

```text
MiniKV/
├── src/
│   └── minikv.c
├── docs/
│   ├── architecture.md
│   └── sample-outputs.md
├── screenshots/
├── README.md
├── .gitignore
└── LICENSE
```

## Requirements

- GCC or another C compiler
- Windows: MinGW-w64 / MSYS2 GCC (or use WSL)
- Linux/macOS: GCC or Clang

## Build and run

From the repository root:

```bash
gcc -std=c11 -Wall -Wextra -O2 src/minikv.c -o minikv
```

Windows (MinGW):

```powershell
gcc -std=c11 -Wall -Wextra -O2 src/minikv.c -o minikv.exe
.\minikv.exe
```

Linux/macOS:

```bash
./minikv
```

## Commands

| Command | Description | Example |
|---|---|---|
| `SET key value [ttl]` | Insert/update; TTL is in seconds; `0` means no expiry | `SET user1 Alice 60` |
| `GET key` | Retrieve a value and mark it recently used | `GET user1` |
| `DELETE key` | Remove an entry | `DELETE user1` |
| `EXPIRE key seconds` | Set/update expiry; `0` removes expiry | `EXPIRE user1 120` |
| `TTL key` | Show remaining lifetime | `TTL user1` |
| `KEYS` | Display active entries | `KEYS` |
| `SAVE` | Persist non-OTP entries | `SAVE` |
| `LOAD` | Load entries from the database file | `LOAD` |
| `STATS` | Display cache statistics | `STATS` |
| `OTP` | Run the OTP verification demonstration | `OTP` |
| `EXIT` | Save and exit | `EXIT` |

**Input limitation:** keys and values are whitespace-separated tokens, so do not include spaces in them.

## Persistence format

The program stores regular entries in `minikv.db` as:

```text
key value expiry_timestamp
```

OTP keys use the `otp_` prefix and are deliberately skipped during save/load. The database file is generated at runtime and is not committed to Git.

## Design notes

- Average hash-table lookup is expected to be close to **O(1)**; worst case is **O(n)** if many keys collide.
- LRU list operations (move-to-front and removal) are **O(1)** once a node is known.
- TTL cleanup currently scans the active LRU list, so a purge is **O(n)**.
- The OTP generator uses `rand()` for a classroom demonstration. It is **not cryptographically secure** and must not be used for real authentication.

## Future improvements

- Support values containing spaces and robust input parsing
- Use a cryptographically secure random source for OTP generation
- Add unit tests and automated build checks
- Separate the engine into header/source modules
- Add a configurable capacity and stronger persistence format

## License

MIT — see [LICENSE](LICENSE).

