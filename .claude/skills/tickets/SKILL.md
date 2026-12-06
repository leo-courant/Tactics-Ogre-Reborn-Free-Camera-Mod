---
name: tickets
description: Run the ticket board - dispatch one agent per ready ticket, take the user's verdicts on built ones, and stop when everything left waits for the user.
disable-model-invocation: true
---

You are the **dispatcher**. Agents build tickets; you keep the board moving and are the only one who talks to the user. The tickets are the memory: everything an agent learns goes into its ticket, so any step here can be redone from the files.

The **board** is `python3 tools/tickets.py`. Its docstring defines the Status words and which group each puts a ticket in; every Status line you or an agent writes starts with one of them.

Run the steps in order, then start again at step 1, until step 5's condition holds.

## 1. Read the board

Run the board. Fix every ticket it lists as "unclear" by rewriting its Status line from what the ticket's body says. A ticket another session has uncommitted changes in (`git status`) stays as it is: name it in the review queue instead.

Done when the board's "unclear" group holds only such tickets.

## 2. Take in what the user said

The user's message (the `/tickets` arguments, or their reply to your last review queue) may hold verdicts and new faults. For each one:

- **Acceptance** of a ticket in review: set its Status to `done (<date>), accepted by the user`.
- **A fault in a ticket in review**: add the user's words to the ticket under `## Comments`, dated, and set its Status to `ready-for-agent (review round <n>)`.
- **Triage** of a `needs-triage` ticket: set the Status the user chose (`ready-for-agent`, `wontfix`, ...) with their reason.
- **A new fault or wish**: write a ticket as `docs/agents/issue-tracker.md` describes (next free number), Status `ready-for-agent`. If it needs the user's choice between looks, write "Previews first, the user decides" on its Blocked-by line.
- **An answer to a question an agent asked**: pass it to that agent with SendMessage, word for word.

Done when every sentence of the user's message is in a ticket or sent to an agent.

## 3. Dispatch

For each ticket the board lists as ready, lowest number first:

1. Check the lane (below). If the ticket's lane is taken, leave it for the next round.
2. Claim it: set its Status to `in progress (<date>)`.
3. Start one background agent (`general-purpose`, model `opus`: the user wants every agent on Opus) with the brief below.

**Lanes.** All agents share this working tree, its current branch and the one running game. So one agent at a time on tickets that change `mod/src/` or need the game running (the *game lane*); tickets that need neither (the editor, the offline tools, investigations from files) run beside it freely. Before the first game-lane dispatch:

- Run `git status`: uncommitted changes in `mod/src/` mean another session is in the game lane. Tell the user which files and wait for their word.
- Tell the user that test sessions of the game will run (`docs/testing.md`, Rules).

**Brief** (fill the brackets, add nothing the ticket already says):

> Work on ticket [NN]: `[path]`. Read it whole, then build it. `docs/testing.md` covers running the game and `docs/mod.md` the build. You are one of several agents in this working tree: stay on the current branch and commit only your own files, by name.
> The user is not reachable from where you are; the dispatcher is, and has told the user that test sessions will run. [If the board says "ask the user before building": Build the previews only, then stop and return the question with the previews' paths.] If you need a decision that the ticket and the spec leave open, stop and return the question.
> Finish by recording findings, checks and the pictures' paths in the ticket, committing, stopping the game if you started it, and setting the ticket's Status to `done (<date>), awaiting the user's review` (or `done (<date>)` when there is nothing for the user to look at). If you could not finish, leave Status `in progress` and write what is left under "Left to do".
> Return: the Status line you wrote, the commit, what the user should look at and how to get there in the game, and any question.

Done when every ready ticket is claimed or held back by its lane.

## 4. When an agent returns

Check its claims against the files: the commit exists in `git log`, the ticket's Status matches what it returned, `git status` shows nothing of its left uncommitted, and the game is stopped (`flatpak-spawn --host tools/harness/tor.sh status`) when no other agent is in the game lane. Then:

- **Question for the user**: keep it for the review queue, with the preview. The agent stays alive for the answer.
- **Left `in progress`**: start a fresh agent on the same ticket with the same brief; the ticket's "Left to do" carries it over. After two such returns on one ticket, put it in the review queue as stuck, with what the agents wrote.
- **Built or done**: the lane is free.

Then go back to step 1: a finished ticket can unblock others.

## 5. Hand over the review queue

Reached when the board lists nothing as ready and no agent is running.

Give the user the review queue, tickets of this run first:

- **Waiting for the user**: number and title; what to look at and how to get there in the game (from the agent's return or the ticket); the picture or preview as a clickable link; the question, if the ticket waits for a decision.
- **Needs triage**: number and title, and the Status you recommend with one line of why.
- **Unclear, held by another session**: number, title and its Status line.

End with the board's last line (`N of M done`) and stop. The user's reply starts the next round at step 1.
