# The sky maps hang as a floating staircase, finished by hand

On the twelve sky maps, `bg111_01` to `bg111_12`, every column of the turned views hangs a limited depth under its own top. That depth is about as deep as the game's own sides hang on that map at 0°. High parts do not reach down to the low parts' bottom: under them is sky. Each column's foot ends in the game's crumbling rock tile, and nothing is filled in between the rock points. The generator gives every map this starting shape. The user then finishes each map by hand in the editor's Base tool, cutting or deepening columns.

Decided by the user on 2026-12-07, in ticket 58's interview. It reverses ticket 34's round 8 (a flat base per island) on these twelve maps only.

## Why

- **The sky is part of the look.** The sky maps' charm is the "floating staircase": "the difference between a solid staircase built on a solid wall and a floating staircase which doesn't have a wall underneath" (the user). At 0° the game shows sky under short columns, between pieces and around hanging rocks.
- **The checks pushed toward cubes.** Ticket 34's eight rounds counted every bit of sky inside the outline as a fault. Filling under the islands always lowered that count, and nothing measured the shape, so the maps ended as "large cubic brutalist maps" (the user).
- **A finite set is faster by hand.** No general rule gave every map the right shape: ticket 34's rounds and ticket 55's proposal each traded one fault for another. On twelve maps the user picks and corrects each one in the editor, as an artist would.

## Considered options

- **Ticket 34 round 8, a flat base per island:** what the mod has done since 2026-12-07. Rejected: it turns the islands into blocks.
- **Ticket 55's proposal, the bottom following the depth at the island's edge:** rejected. In the offline pictures it is still mostly a block (ticket 58, variant B). The user still chose it for `bg111_10` at 90°, and the editor's deepen tool can give a map that shape where wanted.
- **A separate shape per Quarter Angle:** rejected. A column's depth shows from more than one side, and the view passes between Quarter Angles during a turn.
- **Corrections written by an agent into a table of the mod:** rejected. The user marks and cuts in the editor themselves, and sees the result live.

## Consequences

- **What counts as a fault changes.** Sky seen past or under the island is wanted. A fault is sky seen through something that should be solid (a slot in a wall, a see-through tile in the middle of a wall), or a face with nothing behind it.
- **The fringe at the foot is drawn, not filled.** The generator puts the game's crumbling tile at each column's foot as a starting point, and does not put a face behind the rock points. Which tile shows stays the user's to paint.
- **The editor's Base tool can do more.** It can cut the game's own sides on turned views (0° stays the game's), and it can deepen a column as well as cut it. Each edit is a line added to the user's edits file. Nothing already in the file is rewritten.
- **Other maps are unchanged.** `bg111_13`, the `bg021` sky ruins and `bg022_01` keep round 8's flat base. Ground maps stay as they are.
- **The 0° view is unchanged.** It is still the game's own on every map.
