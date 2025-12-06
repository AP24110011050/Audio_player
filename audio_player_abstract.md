# Audio Player System — Abstract

The **Audio Player Simulation** written in C models the behavior of a media player through a command‑line interface. While it does not play actual audio, it simulates playback logic using metadata such as song ID, title, artist, and duration. The system tracks play events, supports partial and repeated plays, maintains per‑song history logs, calculates total listening time, manages liked songs, and records most‑played tracks.

A simple user authentication system loads and stores user credentials in a text file. Play events are logged with timestamps, enabling session tracking through `output.txt` or log files. The data structures rely on linked lists for songs, playback history, users, and actions.

This project demonstrates key programming concepts including linked lists, file I/O, timestamped event history, menu‑driven CLI design, and modular data handling. It is ideal for learning structured C programming and building foundational multimedia simulation systems.
