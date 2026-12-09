#pragma once

/* The mod's parts that are off (ticket 83). A part is off when the game's code
 * it needs wasn't found, so it can't start (usually: a game update moved it).
 * Each part's install calls part_off where its log line says it is off or
 * stock; the Version Notice shows how many. Ticket 84 uses the same list to
 * keep Camera Mode off when a part the turned view needs is among them. */

/* Marks the named part off (once per name; later calls with the same name
 * count nothing more). Call it next to the log line that says why. */
void part_off(const char *name);

/* How many parts are off. */
int parts_off(void);

/* The off parts' names, comma separated, for the log ("" if none). */
const char *parts_off_names(void);
