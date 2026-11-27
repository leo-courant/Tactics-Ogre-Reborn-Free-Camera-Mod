# In-game camera survey

What the unmodded game's battle camera does, watched through the test harness ([testing.md](testing.md)) in ticket 02. The Battle is The Gates of Almorica from test save 001, on 2026-11-27. Screenshots and the clip are in `analysis/harness/` (gitignored): `sv-*.png` and `clip-views-zoom.mp4`.

## Camera states

The camera has 3 Preset Views × 3 zoom steps, so 9 states in all. The battle menu's **Camera** entry ("Change the camera angle and zoom level") shows them as a 3×3 picker: columns are the views, rows are the zoom steps.

| Preset View | Yaw from the Default View | Tilt | Height |
|---|---|---|---|
| Bird's-eye View (left) | 45° one way: the map turns 45° clockwise on screen | about 84° (nearly straight down) | looks flat (vertical faces can't be seen from straight down) |
| Default View | — (the grid runs diagonally on screen) | 30° below horizontal (confirmed from the view matrix in ticket 04) | shown: walls, steps and cliffs |
| Bird's-eye View (right) | 45° the other way: the map turns 45° counter-clockwise | about 84° (nearly straight down) | looks flat |

- The two Bird's-eye Views are 90° apart. Each lines the grid up with the screen edges.
- The game doesn't flatten height in Bird's-eye View. It tilts the camera to about 84° below horizontal, nearly straight down, which hides vertical faces (ticket 04, [camera-code.md](camera-code.md)).
- The camera stays centred on the cursor in every view.

**Stepping between views.** Each control below moves one column in the picker. The steps don't wrap: "left" from the left Bird's-eye View does nothing, and likewise on the right.

| Control | Steps to |
|---|---|
| Right stick left / right | the view on that side |
| J / L ("Camera: Rotate Left/Right") | the view on that side |
| Mouse | nothing: middle-click, the wheel and drags with any button don't change the view |

The step **is animated**. Over about 0.3 s the yaw and the tilt both pass through in-between values (`clip-views-zoom.mp4`, around 4.5 s). So the game's camera can already show any yaw. It just only rests at three.

**Zoom.** There are three steps: Near, Default and Far.
- Right stick up/down, or I/K, moves one step per press, animated over about 0.2 s. Holding the stick still moves only one step.
- The steps don't wrap.
- Zoom works the same in every view and carries over when the view changes.
- The mouse wheel does nothing.

## The D-pad follows the view

The game already turns cursor movement to match the view:

| View | Up | Right |
|---|---|---|
| Default View (Cursor Movement: Style A, the default) | up-right on screen | down-right on screen |
| Either Bird's-eye View | straight up the screen | straight right |

So "up" moves the cursor to a different grid square in each view. Ticket 09 extends this; it doesn't invent it.

The keyboard cursor keys are W/A/S/D and numpad 8/4/2/6. The arrow keys scroll the screen and don't move the cursor.

## When the game changes the view by itself

**The player's view sticks** while the player is in control: on the command ring, while picking a Move destination, during the move, while choosing a facing, and through the enemy turns that follow, as long as those turns are only movement.

**Snap-back to the Default View** happens when the battle plays something out:
- skill and attack animations, our own guests' and the enemy's (Warren's Meditate, the enemy's Sparksphere);
- story and tutorial dialogue.

Once it has snapped back, the Default View stays for the rest of the AI turns, through further movement too.

**Restore.** When a player unit's turn starts again, the game puts back the Preset View the player last chose. This was seen with the left Bird's-eye View: it was back when Denam's next turn came. Whether a non-default zoom step is restored too wasn't tested, because the zoom was at Default throughout.

**Auto-Center Selection** (Options › Assist Features, default Off; its help text: "automatically center the screen on selected destination or target"):

| Setting | Picking a Move destination or an attack target |
|---|---|
| Off | No view change, in any view. |
| On, starting from the Default View | The game switches to the **right** Bird's-eye View. Leaving that step, by confirming or cancelling, goes back to the Default View. The player can still step views while picking. |
| On, starting from a Bird's-eye View | No view change. |

**Not seen:**
- A unit standing behind a tall wall: no unit on this map was hidden from the Default View, so this case wasn't tried.
- Cycling units with LB/RB (eight units, some next to the castle walls) only pans the camera, never changes the view.

## Controller in a Battle

The game's own bindings, from Options › Controls › Assign Buttons. They can be rebound, but the sticks and the D-pad can't.

| Input | Action in a Battle |
|---|---|
| A / B / Y / X | Confirm, Cancel, Interrupt / Sub-commands, Shortcuts |
| Start / Back | Battle menu (free cursor), Detailed Help |
| LB / RB | Switch Unit left/right (the camera pans to the unit) |
| **LT (L2)** | **"Switch Category: Left / Chariot Tarot"**: in a Battle it uses the Chariot Tarot. It had no effect this early in the story (the Tarot isn't unlocked yet), but the binding is there. |
| RT (R2) | "Switch Category: Right / Unit Details or List" |
| **L3** | **Toggle Battle Speed** (fast-forward) |
| R3 | HP Bars (cycles the display) |
| Left stick | Pans the camera; the cursor stays put |
| Right stick | Steps the view (left/right) and zoom (up/down) |
| D-pad | Moves the cursor |

**Answer for ticket 08: the game uses both L2 and L3 in a Battle.** No button on the pad is left free: every face button, shoulder, trigger, stick click, Start and Back is bound (Guide belongs to Steam). So the agreed fallback, "another free button for Camera Mode", has no button to fall back to. This needs a decision before ticket 08; see the ticket 02 result.

## Keyboard and mouse in a Battle

The default Key Bindings (24 actions):

| Action | Keys |
|---|---|
| Cursor up/down/left/right | W S A D, numpad 8 2 4 6 |
| Scroll screen | arrow keys |
| Camera zoom in/out | I / K |
| Camera rotate left/right | J / L |
| Confirm | Space, Enter |
| Cancel | C, Backspace |
| Interrupt / Sub-commands | Left Shift, Right Shift |
| Shortcuts | Left Ctrl, Right Ctrl |
| System / battle menu | Esc |
| Detailed Help | F1 |
| Switch unit | Q / E |
| Chariot Tarot / category left | Z |
| Unit details / category right | X |
| Toggle battle speed | F2 |
| HP bars | F4 |

**Free keys.** Each of these was pressed in a Battle with the free cursor up, with screenshots compared before and after. None did anything visible:

- Letters: Tab, R, T, Y, U, O, P, F, G, H, V, B, N, M
- Digits and symbols: 1–0, `- = [ ] ; ' , . / \` and backtick
- Function keys: F3, F5–F12
- Editing keys: Insert, Delete, Home, End, Page Up, Page Down
- Numpad: 0, 1, 3, 5, 7, 9, + − * /, the decimal point, Enter

The comparison does catch view changes, panning and menus: J/L, Q and the battle menu all stood out clearly. It can miss a tiny HUD change, though: F4's HP-bar toggle didn't register. Alt, Caps Lock, Super and the extra mouse buttons weren't tried.

**Mouse:**

| Input | Effect |
|---|---|
| Left click | Picks squares and UI elements |
| Right click | Opens a help/inspect mode (yellow dots on the UI) |
| Middle click | Cycles the HP bars, like R3 and F4 |
| Wheel | Nothing in a Battle |
| Drags with any button | Don't move the camera |

## Other things seen

- The prompts follow the last device used: Xbox glyphs, keyboard keys, or plain mouse icons.
- The battle menu's System Menu has "Return to Title (Quick Save)". It's a way to save mid-Battle, but it writes a save, so the harness doesn't use it.
- Auto-Center Selection was turned On for the test and set back to Off afterwards. Options live in `SYSTEM-00000000.SAV`, which Steam Cloud syncs.
