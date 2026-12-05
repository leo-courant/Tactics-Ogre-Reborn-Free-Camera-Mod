# tactics-ogre-reborn-free-camera

## Agent skills

### Issue tracker

Issues live as local markdown files under `.scratch/<feature>/`. See `docs/agents/issue-tracker.md`.

### Triage labels

Default five-role vocabulary (needs-triage, needs-info, ready-for-agent, ready-for-human, wontfix), recorded as a `Status:` line in each issue file. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: one `GLOSSARY.md` + `docs/adr/` at the repo root. See `docs/agents/domain.md`.

### Ticket board

`python3 tools/tickets.py` lists every open ticket by what it waits for, read from the first words of each `Status:` line (its docstring lists the words). Set `in progress` when you take a ticket. `/tickets` runs the whole board from one session: it gives each ready ticket to an agent and comes back with the list of what waits for the user.
