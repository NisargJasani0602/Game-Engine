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

## Run Order

Start processes in this order (each in its own terminal):

1) Discovery server (hands out peer roster for P2P and registers clients)

```bash
./build/discovery_server
```

2) Game server (authoritative automoving environment + snapshot broadcast)

```bash
./build/server_app            # add --env-only to omit player states
```

3) Client(s)

```bash
./build/client_app            # default client-server mode
./build/client_app --p2p      # hybrid P2P mode (auto peer roster via discovery)
```


Details:
- Discovery listens on `tcp://*:5550`. `client_app` auto-registers to `tcp://localhost:5550` and learns peer endpoints.
- Server binds commands on `tcp://*:5555` and snapshots on `tcp://*:5556`.
- Multiple clients can start anytime.
- In `--p2p` mode, the server should be run with `--env-only` if you want it to omit player states and only broadcast the environment.

Environment-only mode (manual override):

```bash
./build/server_app --env-only
```

---

## Command-line options summary

Client (`client_app`):

- `--p2p` enables hybrid P2P player exchange (peers discovered dynamically via the discovery server).

Server (`server_app`):

- `--env-only` or `--no-player-updates` forces snapshots to include environment only.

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

- Clients can join from other machines: point them at the discovery server host by editing the discovery address in `ClientNetwork::discoverAndRegister` or adding a small CLI flag.
- Clients that run without `--p2p` while the server is in environment-only mode will not receive remote player updates. Make sure every participant agrees on the mode.
- Discovery currently runs on a fixed port (5550) and provides a simple roster. You can extend it to proxy game-server addresses or implement leave/unregister on client exit.

Enjoy experimenting!
