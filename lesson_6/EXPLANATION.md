# Lesson 6 — Runtime Investigation: explanation

## The guarantee

The control thread represents time-critical work: whenever the event timer
fires, control is supposed to pick up that event and start handling it
within **10 ms**. That's the rule in the code (`CONTROL_DEADLINE_US`,
[src/main.c:14](src/main.c#L14)): if it takes longer than that, it counts as
a missed deadline.

## What we actually measured

Not "how long control takes to finish," but **how long it takes to even
start**: the time between the timer firing and control picking the event up
off its queue. In the code, that's the gap between the timestamp taken the
instant the timer fires ([src/main.c:35](src/main.c#L35)) and the moment
control dequeues it ([src/main.c:67](src/main.c#L67),
[src/main.c:75](src/main.c#L75)). That gap is what gets compared against the
10 ms budget.

## What went wrong

There's a second thread, `maintenance`, doing background housekeeping. It's
not urgent — it has no deadline — but it does its work in one uninterrupted
45 ms chunk (`k_busy_wait(45000)`, [src/main.c:106](src/main.c#L106)) instead
of in small, interruptible pieces.

The bug was that `maintenance` was accidentally told to run with **higher
priority** than `control`. In Zephyr, priority numbers work backwards from
what you'd expect: *lower number = more important*. The original code had
`control` at priority 7 and `maintenance` at priority 4 — so, to the
scheduler, the background cleanup job was more important than the
time-critical one.

**Both threads become ready at exactly the same moment** — the timer interrupt
hands work to both of them back to back. When that happens, the scheduler
doesn't share the CPU fairly between them; it simply runs whichever one it
considers more important. Since `maintenance` outranked `control`, it ran
first, and because it never pauses or checks in with the scheduler during
its 45 ms busy-wait, there was nothing to interrupt it. `control` just sat
there, ready but not running, for the entire 45 ms.

You can see this exact sequence captured in
[homework_output/delay_trace_excerpt.txt](homework_output/delay_trace_excerpt.txt)
for event `seq=2`: both threads are marked ready, `maintenance` is the one
switched in, there's a 45.14 ms busy-wait, and only after `maintenance` goes
back to sleep does `control` finally get switched in and dequeue its event —
50811 µs (about 50.8 ms) after the timer fired. That's roughly five times
over budget, and it's not a one-off: [homework_output/latency_original.log](homework_output/latency_original.log)
shows the same ~50 ms miss on essentially every single event.

In short: a low-priority background chore was mistakenly marked as more
important than an urgent task, so every time they both needed the CPU at
once, the urgent task had to wait for the chore to finish first.

## Why swapping the priorities fixes it

The fix was simply to flip the two numbers: `control` is now priority 4 and
`maintenance` is priority 7 ([src/main.c:8-9](src/main.c#L8-L9)). Now when
the timer fires and both threads become ready at once, the scheduler picks
`control` first, since it's the one marked more important.

`control`'s actual work — grab the event, log it — takes only microseconds,
so it finishes almost immediately and goes back to waiting. Only then does
`maintenance` get the CPU for its 45 ms busy-wait. And because `maintenance`
is now the *lower*-priority thread, it's no longer "safe" from
interruption: the moment the next timer event makes `control` ready again,
the scheduler yanks the CPU away from `maintenance` mid busy-wait and gives
it to `control` right away — even though `maintenance` never explicitly
paused. That's the core idea: once `control` outranks `maintenance`, it
simply can't be made to wait behind it anymore.

[homework_output/latency_fixed.log](homework_output/latency_fixed.log)
confirms this: with the same code, same timer period, and same 45 ms
maintenance workload, every event now meets the 10 ms deadline.

## Evidence index

- `homework_output/latency_original.log` / `latency_fixed.log` — console
  output, same detector and workload, before/after the priority swap.
- `homework_output/trace_original/` / `trace_fixed/` — raw CTF trace
  (`channel0_0` + `metadata`) and full Babeltrace decode, both runs.
- `homework_output/delay_trace_excerpt.txt` — the annotated excerpt above,
  pulled from `trace_original/decoded.txt`.
- `homework_output/original_shell_output.txt` /
  `fixed_shell_output.txt` — `kernel thread list` output showing the two
  threads' priorities and states, before/after.
