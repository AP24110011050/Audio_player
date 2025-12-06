# Audio Player (C) — README / Documentation

## Project overview
This is a simple **audio player simulation** written in **C**. It simulates playback (no real audio output) and provides features useful for learning data structures and file I/O:
- Song metadata (id, title, artist, duration)
- Play / Repeat / Partial-play simulation
- Play counts, liked/unliked songs
- Per-song play history (who, when, seconds played)
- User accounts (register / login) with credentials stored in `credentials.txt`
- CLI menu and session logging to `player_output.txt`
- Linked-list based implementation (songs, users, credentials, history)

## Files produced
- `credentials.txt` — stores `username:password` lines (created/updated by program)
- `player_output.txt` — appended runtime logs (created by program)
- `credentials.txt`, `output.txt`, `documentation.md` — provided with this repo for example/demo

## Compile
Requires a C compiler (gcc/clang).

```bash
gcc -std=c11 -O2 -o audio_player audio_player.c
```

## Run
```bash
./audio_player
```

Program will create/append `player_output.txt`. If `credentials.txt` exists, it will be loaded at startup.

## Usage (CLI)
1. Choose an option at startup:
   - `1` login
   - `2` register
   - `3` exit

2. After logging in, use commands:
```
list                - list all songs
play <ID> [sec]     - play a song (optional seconds for partial play)
repeat <ID> <N>     - repeat song N times
like <ID>           - toggle like
history <ID>        - show song history
liked               - show liked songs
mostplayed          - show most played
total               - show total time played
logout              - logout and exit
exit                - exit program
```

### Example session
```
1) login
username: aditya
password: password123
> list
> play S001
> like S001
> total
> logout
```

## Sample credentials (included)
- `aditya:password123`
- `riya:pass456`

## Notes & extensions
- This is a simulation: to add real audio playback, integrate with an audio library (e.g., libao, SDL2).
- Consider adding:
  - Persistent song database (JSON/CSV)
  - Password hashing instead of plain text
  - GUI or web front-end
  - Unit tests and CI

## License
Feel free to use and modify. Add a LICENSE file if you plan to publish the repository.

