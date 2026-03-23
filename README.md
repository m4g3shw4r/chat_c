# chat_c

Multi-client TCP chat server in C using `poll()` and a custom binary wire protocol.

## Features
- `poll()`-based server — handles up to 16 clients in a single thread, no thread-per-client
- Custom binary wire protocol: `[MAGIC 2B][TYPE 1B][LENGTH 2B][PAYLOAD][CRC-8]`
- CRC-8 checksum on every packet — corrupted frames detected and dropped
- Message types: HELLO, CHAT, BROADCAST, FILE_START, FILE_DATA, FILE_END, SYS
- Usernames + HH:MM:SS timestamps on every message
- File transfer: `/file <path>` — chunked at 2KB per packet
- Join/leave system notices broadcast to all clients

## Build
```bash
make
```

## Run
```bash
# Terminal 1
./server

# Terminal 2+
./client              # localhost
./client 192.168.x.x  # remote IP
```

## Commands
```
/file <path>   send a file to all clients
/quit          disconnect
```

## Wire Protocol
```
[ 0xEB 0xCC ][ TYPE 1B ][ LENGTH 2B ][ PAYLOAD up to 4096B ][ CRC-8 1B ]
```
