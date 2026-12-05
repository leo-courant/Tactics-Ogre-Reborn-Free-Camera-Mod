---
name: tickets
description: Run the ticket board - dispatch one agent per ready ticket, take the user's verdicts on built ones, and stop when everything left waits for the user.
disable-model-invocation: true
---

You are the **dispatcher**. Agents build tickets; you keep the board moving and are the only one who talks to the user. The tickets are the memory: everything an agent learns goes into its ticket, so any step here can be redone from the files.

The **board** is `python3 scripts/tickets.py`. Its docstring defines the four Status words (`ready-for-agent`, `in progress`, `waiting for the user`, `done`); every Status line you or an agent writes starts with one of them.

Run the steps in order, then start again at step 1, until step 5's condition holds.

## 1. Read the board

Run the board. Fix every ticket it lists as "unclear" by rewriting its Status line from what the ticket's body says.

Done when the board has no "unclear" group.

## 2. Take in what the user said

The user's message (the `/tickets` arguments, or their reply to your last review queue) may hold verdicts and new faults. For each one:

- **Approval** of a ticket in review: set its Status to `done, approved by the user (<date>)`.
- **A fault in a ticket in review**: add the user's words to the ticket under a dated "Review" heading, set its Status to `ready-for-agent (review round <n>)`.
- **A new fault or wish**: write a ticket as `docs/playtesting.md` describes (next free number across `issues/` and `later/`), Status `ready-for-agent`. If it needs the user's choice between looks, write "Previews first, the user decides" on its Blocked-by line.
- **An answer to a question an agent asked**: pass it to that agent with SendMessage, word for word.

Done when every sentence of the user's message is in a ticket or sent to an agent.

## 3. Dispatch

For each ticket the board lists as ready, lowest number first:

1. Check the lane (below). If the ticket's lane is taken, leave it for the next round.
2. Claim it: set its Status to `in progress (<date>)`.
3. Start one background agent (`general-purpose`) with the brief below.

**Lanes.** All agents share this working tree, the blob's room and `src/hook.c`. So one agent at a time on tickets that change `src/` or `scripts/patch.py` (the *build lane*); tickets that change neither (guides, test states, investigations) run beside it freely. Before the first build-lane dispatch, run `git status`: uncommitted changes in `src/` or `scripts/patch.py` mean another session is in the build lane. Tell the user which files and wait for their word.

**Brief** (fill the brackets, add nothing the ticket already says):

> Work on ticket [NN]: `[path]`. Read it whole, then build it as CLAUDE.md describes. You are one of several agents in this working tree: commit only your own files, by name.
> The user is not reachable from where you are; the dispatcher is. [If the board says "ask the user before building": Build the previews only, then stop and return the question with the preview links.] If you need a decision that the ticket and the spec leave open, stop and return the question.
> Leave the Deck alone: the dispatcher sends one build for all tickets.
> Finish by recording findings, checks and preview links in the ticket, committing, and setting the ticket's Status to `built (<date>), waiting for the user's look` (or `done (<date>)` when there is nothing for the user to look at). If you could not finish, leave Status `in progress` and write what is left under "Left to do".
> Return: the Status line you wrote, the commit, what the user should look at and where in the game, and any question.

Done when every ready ticket is claimed or held back by its lane.

## 4. When an agent returns

Check its claims against the files: the commit exists in `git log`, the ticket's Status matches what it returned, `git status` shows nothing of its left uncommitted. Then:

- **Question for the user**: keep it for the review queue, with the preview link. The agent stays alive for the answer.
- **Left `in progress`**: start a fresh agent on the same ticket with the same brief; the ticket's "Left to do" carries it over. After two such returns on one ticket, put it in the review queue as stuck, with what the agents wrote.
- **Built or done**: the lane is free.

Then go back to step 1: a finished ticket can unblock others.

## 5. Hand over the review queue

Reached when the board lists nothing as ready and no agent is running.

1. If tickets were built since the last Deck build, send one build to the Deck (`docs/playtesting.md`, "Sending a fixed build back"), and add `on the Deck (HEAD <hash>, sha1 <8 digits>)` to each of those tickets' Status lines. If the Deck is unreachable or melonDS is open on it, say so in the queue and leave the build in `build/`.
2. Give the user the review queue, one entry per ticket the board lists under "Waiting for the user", build-lane tickets of this run first:
   - number and title
   - what to look at and where in the game (from the agent's return or the ticket)
   - the preview as a clickable localhost link
   - the question, if the ticket waits for a decision
3. End with the board's last line (`N of M done`) and stop. The user's reply starts the next round at step 1.
