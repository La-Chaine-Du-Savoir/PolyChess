**English** | [Français](./README.fr.md)
# PolyChess - Online Chess Project

This project, created in a university setting, is an online chess game application based on a distributed client-server architecture.

## Architecture

The system consists of several entities that communicate with each other:

1. **Main Server (`server`)**: The entry point of the application. It handles user authentication, matchmaking, and load balancing by delegating game creation to `workers`.
2. **Workers (`worker`)**: Slave processes that register with the main server. Their role is to launch and supervise game rooms (`gameroom`) at the server's request. This approach distributes the load and isolates games from one another.
3. **Game Rooms (`gameroom`)**: Each game room is an independent process that manages a single chess game. It communicates directly with both players over UDP for transmitting moves and chat in real time.
4. **Client (`client`)**: The command-line client application that users launch to connect to the server, find a game, and play.
5. **Seeder (`seeder`)**: A utility to populate the database with test users and game histories.

## Prerequisites

- A C compiler (tested with `gcc`)
- The `make` utility
- `pthread` for thread management

## Compilation

A `Makefile` is provided to automate compilation.

- **To compile all executables** (DEBUG mode by default):
  ```bash
  make
  ```
- **To compile in RELEASE mode** (with optimizations):
  ```bash
  make DEBUG=0
  ```
- **To clean build files**:
  ```bash
  make clean
  ```
All executables will be generated in the `build/` directory.

## Usage

Here is how to launch and use the application.

### 1. Start the Main Server

The server must be started first. It listens for connections from clients and workers.

```bash
./build/server -p <port> -n <threads>
```
- `-p <port>`: (Optional) The server's listening port. If not specified, a port will be assigned automatically.
- `-n <threads>`: (Optional) The number of threads to use to handle client requests (default: 5).

### 2. Start One or More Workers

Workers need to know the server's address in order to register with it.

```bash
./build/worker -si <server_ip> -sp <server_port> -p <worker_port>
```
- `-si <server_ip>`: (Optional) The IP address of the main server (default: `127.0.0.1`).
- `-sp <server_port>`: (Optional) The port of the main server (default: `8080`).
- `-p <worker_port>`: (Optional) The port on which the worker will listen for commands from the server. If not specified, a port will be assigned automatically.

### 3. Start the Client

Each player launches an instance of the client to connect.

```bash
./build/client <server_ip> <server_port>
```
- `<server_ip>`: The IP address of the main server.
- `<server_port>`: The port of the main server.

Once connected, the client displays an interactive menu that allows you to:
- Register or log in.
- Join matchmaking to find an opponent.
- View your profile and game history.
- Watch games as a spectator.

### 4. `seeder` Utility

To populate the `users.data` and `histories.data` files with test data (users, pre-recorded games), run:

```bash
./build/seeder
```

## Contributors

- Antoine ARGAILLOT
- Thibaut SCOTO DI SUOCCIO
- Norman FRANÇOIS