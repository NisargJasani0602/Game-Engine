# Feeling Loopy

A lightweight SDL3/C++ playground that has grown into a tiny networked platformer sandbox. The project demonstrates:

- a custom 2D engine (simulation, collision, animation, input)
- a server authoritative mode (server drives automoving entities, clients drive their own players)
- an optional hybrid peer-to-peer mode where clients exchange player state directly while the server continues to broadcast the environment

---

## Build

```bash
mkdir -p build
cd build
cmake ..
make -j
```

Requirements:

- C++17 compiler
- SDL3 + SDL3_image (vendored in the repo)
- ZeroMQ + cppzmq (pkg-config is used to locate them)

---

## Running

### 1. Start the server (automoving authority)

```bash
./build/server_app
```

The server owns the environment (moving platforms, spikes, etc.) and periodically broadcasts snapshots. When a P2P client connects it will automatically switch to environment-only snapshots (no player state).

### 2. Start a client (default server-relay mode)

```bash
./build/main
```

- The client connects to `tcp://localhost:5555` (commands) and `tcp://localhost:5556` (snapshots).
- Player state is relayed through the server in this mode.

### 3. Hybrid P2P mode

Clients can exchange player state directly while still receiving environment snapshots from the server. Pass `--p2p`, a publish endpoint, and a comma-separated list of peer endpoints.

Example (two peers on the same machine):

```bash
# Terminal A
./build/main --p2p --pub tcp://localhost:6001 --peers tcp://localhost:6002

# Terminal B
./build/main --p2p --pub tcp://localhost:6002 --peers tcp://localhost:6001
```

- Each client binds the address listed in `--pub` (PUB socket for its `PlayerState`).
- The list provided to `--peers` is subscribed to (SUB socket). Add as many peers as you need:

  ```bash
  ./build/main --p2p \
      --pub tcp://localhost:6003 \
      --peers tcp://localhost:6001,tcp://localhost:6002
  ```

- On the first P2P connection the client sends a `PreferP2P` command to the server, which disables player-state broadcasting. The server keeps publishing automoving/environment snapshots so everyone stays in sync.

### 4. Environment-only mode (manual override)

If you want the server to omit players even for non-P2P clients:

```bash
./build/server_app --env-only
```

---

## Command-line options summary

Client (`main`):

| Option | Description |
| ------ | ----------- |
| `--p2p` | Enables hybrid P2P player exchange. |
| `--pub <endpoint>` | PUB bind address for this client (default: `tcp://*:6000`). |
| `--peers <list>` | Comma-separated SUB endpoints for other peers. |

Server (`server_app`):

| Option | Description |
| ------ | ----------- |
| `--env-only`, `--no-player-updates` | Force snapshots to include environment only. This is set automatically when a client sends `PreferP2P`, but the flag is useful for manual testing. |

---

## Repository layout (high level)

```
src/
  engine/      – simulation, physics, collision, rendering, input glue
  game/        – scene setup (legacy layout pulled in from old_main.cpp)
  network/     – ZMQ client/server plumbing + peer network for P2P
  server/      – dedicated server executable
  client/      – thin helper for capturing input into commands
vendored/      – SDL3 + SDL3_image
media/         – textures used by the demo scene
```

---

## Notes & next steps

- To join over a network, replace `localhost` in `--pub`/`--peers` with reachable IPs (e.g. `tcp://192.168.1.40:6001`).
- Clients that run without `--p2p` while the server is in environment-only mode will not receive remote player updates. Make sure every participant agrees on the mode.
- Roster discovery is currently static (CLI). If you want the server to hand out peer endpoints dynamically, extend `ServerNetwork` to reply with a list of registered peers.

Enjoy experimenting!
