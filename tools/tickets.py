#!/usr/bin/env python3
"""The ticket board: what state every ticket is in, read from the tickets themselves.

    python3 tools/tickets.py              # open tickets, grouped by what they wait for
    python3 tools/tickets.py --all        # the done ones too
    python3 tools/tickets.py --json       # for scripts

It reads every `.scratch/<feature>/issues/NN-*.md`. A ticket's state comes from its
**Status:** line (the labels of `docs/agents/triage-labels.md`, plus the working ones):

    ready-for-agent ...                   ready      an agent can take it
    in progress ... / claimed             building   an agent has it, or left it half done
    ... awaiting the user ... /           review     built; the user has to look or decide
      ... waiting for the user ... /
      ready-for-human ...
    needs-triage ... / needs-info ...     triage     the user has to say what it becomes
    done ... / wontfix ... / resolved     done

"awaiting the user" wins over a leading "done": `done (date), awaiting the user's review`
is in review until the user accepts it.
A ready ticket whose **Blocked by:** line names a ticket that is not done is "blocked".
Anything else is "unclear": fix the ticket's Status line.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent / ".scratch"
ASK_FIRST = re.compile(r"confirm|previews? first|user decides|decision for the user", re.I)


def field(text, name):
    m = re.search(r"^\*\*%s:?\*\*:?\s*(.*)$" % name, text, re.M)
    return m.group(1).strip() if m else ""


def read(path):
    text = path.read_text()
    status = field(text, "Status")
    blocked = field(text, "Blocked by")
    # Only the first sentence says what blocks; the rest is history ("Found in ticket 48").
    first = re.sub(r"\([^)]*\)", "", blocked)
    first = re.split(r"\.(\s|$)", first, maxsplit=1)[0]
    low = status.lower()
    if re.search(r"awaiting the user|waiting (for|on) the user", low) or low.startswith("ready-for-human"):
        state = "review"
    elif re.match(r"(done|closed|wontfix|resolved)\b", low):
        state = "done"
    elif re.match(r"(in progress|claimed)\b", low):
        state = "building"
    elif re.match(r"needs-(triage|info)\b", low):
        state = "triage"
    elif low.startswith("ready-for-agent"):
        state = "ready"
    else:
        state = "unclear"
    title = text.splitlines()[0].lstrip("# ").split(":", 1)[-1].strip() if text else ""
    return {
        "n": int(path.name[:2]),
        "file": str(path.relative_to(ROOT.parent)),
        "feature": path.parent.parent.name,
        "title": title,
        "state": state,
        "status": status,
        "needs": [int(x) for x in re.findall(r"\b\d{2}\b", first)],
        "ask_first": bool(ASK_FIRST.search(blocked)),
        "boxes_open": len(re.findall(r"^- \[ \]", text, re.M)),
    }


def board():
    tickets = [read(p) for p in sorted(ROOT.glob("*/issues/[0-9][0-9]-*.md"))]
    for t in tickets:
        done = {u["n"] for u in tickets if u["state"] == "done" and u["feature"] == t["feature"]}
        waits = [n for n in t["needs"] if n not in done]
        t["waits_for"] = waits
        if t["state"] == "ready" and waits:
            t["state"] = "blocked"
    return tickets


def main():
    tickets = board()
    if "--json" in sys.argv:
        json.dump(tickets, sys.stdout, indent=1)
        return
    heads = [
        ("ready", "Ready for an agent"),
        ("building", "In progress"),
        ("review", "Waiting for the user"),
        ("triage", "Needs triage by the user"),
        ("blocked", "Blocked"),
        ("unclear", "Unclear status (fix the ticket's Status line)"),
    ]
    if "--all" in sys.argv:
        heads.append(("done", "Done"))
    for state, head in heads:
        rows = [t for t in tickets if t["state"] == state]
        if not rows:
            continue
        print(f"{head} ({len(rows)})")
        for t in rows:
            notes = []
            if t["waits_for"] and state == "blocked":
                notes.append("waits for " + ", ".join("%02d" % n for n in t["waits_for"]))
            if t["ask_first"] and state in ("ready", "blocked"):
                notes.append("ask the user before building")
            if state != "done":
                notes.append(t["status"][:110])
            print(f"  {t['n']:02d}  {t['title'][:60]}" + "".join(f"\n        {x}" for x in notes))
        print()
    n_done = sum(t["state"] == "done" for t in tickets)
    print(f"{n_done} of {len(tickets)} done")


if __name__ == "__main__":
    main()
