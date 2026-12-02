# Button behavior (Person 3)

Buttons are active-low: GPIO8 = SW1 (REC), GPIO9 = SW2 (PLAY), GPIO10 = SW3 (CLEAR).
Each press is debounced (20 ms) and produces exactly one event.

| Current mode | REC (SW1) | PLAY (SW2) | CLEAR (SW3) |
|---|---|---|---|
| IDLE | Clear the canvas and enter DRAW | Start playback (calls `play_start`) and enter PLAY | Ignored |
| DRAW | Confirm the drawing: send points to Person 2 (`submit_drawing`), return to IDLE | Ignored | Clear the canvas and stored points, stay in DRAW |
| PLAY | Stop playback (`play_stop`), clear the canvas, enter DRAW | Stop playback (`play_stop`), return to IDLE | Ignored |

Mode transitions:

```
IDLE --REC--> DRAW --REC (confirm)--> IDLE --PLAY--> PLAY
  ^             |  ^                     ^              |
  |             +--CLEAR (stay in DRAW)  |              |
  +-------------------PLAY (stop)--------+--------------+
                       PLAY mode --REC--> DRAW
```

Notes for the team:
- Confirming a drawing returns to IDLE and does not start playback; the user presses PLAY next. If the team prefers auto-play after confirm, change one line in `ui_handle_buttons()` (`src/ui/ui.c`).
- Person 4 can read the current mode with `ui_mode()` to drive the seven-segment display and the RGB LED.
- If fewer than 2 points were drawn, REC in DRAW mode returns to IDLE without calling `submit_drawing`.
