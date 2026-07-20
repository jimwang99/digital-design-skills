---
name: act-learn-improve
description: Use when a significant work phase has finished and reality diverged from the plan — especially when tests pass but specifications, assumptions, skills, or guidelines proved wrong or incomplete
---

# Act-Learn-Improve

## Overview

**Fixing the artifact is not learning.** Updating a wrong spec is a fix. Understanding *why* the spec was wrong and *what class of error* it represents is learning. This skill enforces the discipline of structured reflection before moving on.

The cycle is: **Act** (do the work) -> **Learn** (document what reality taught you) -> **Improve** (identify and prioritize artifact or process changes for human approval). Applying those changes is a separate work phase.

## When to Use

```text
[Work phase completed]
          |
          v
<Reality fully matched plan?> -- yes --> [Move on]
          |
          no: any divergence
          |
          v
[Create learning document]
          |
          v
[Present to human partner] <-----------------+
          |                                    |
          v                                    |
<Review approved?> -- no --> [Revise document]-+
          |
         yes
          |
          v
        [Done]
```

**Triggers:**
- Implementation revealed wrong assumptions in the design
- Debugging uncovered root causes not anticipated by the spec
- Tests found gaps not in the original test plan
- A skill or guideline was incomplete or misleading
- Workarounds were needed that diverge from the documented approach
- You discovered something that "the next person would have to rediscover"

**Do NOT use when:**
- Implementation went exactly as planned (no divergence)
- The only learnings are trivial typos or formatting

## Core Discipline: Separate Fix from Learn

**This is the #1 failure mode.** Agents naturally jump to "fix the spec, update the code, move on." That's necessary but not sufficient.

| Fix (necessary) | Learn (the actual goal) |
|-----------------|------------------------|
| Change config to use correct auth endpoint | "We assumed the auth URL from the old API docs. Lesson: external endpoint URLs must be verified against the live environment before design finalization." |
| Add retry logic for timeout errors | "The design assumed reliable network. Lesson: any external service call is an unreliable dependency — design must specify failure modes and retry policy." |
| Add missing test for concurrent access | "Race condition wasn't in test plan. Lesson: any shared-state operation needs test cases for concurrent and overlapping access patterns." |

The fix addresses THIS instance. The learning prevents THE CLASS of error.

## The Learning Document

After each significant work phase with divergence, create a learning document (or append to an existing one in the working directory). Present it to your human partner for review.

**The structured format below is not optional.** Writing a summary or action list instead of the full format is the #2 failure mode (after conflating fix with learn). The structure forces depth — without it, you'll produce shallow bullet points that miss the root cause and class of error.

### Format

```markdown
# Learnings: [work phase description]
Date: [date]
Phase: [design | implementation | debugging | testing]

## What Happened
[1-3 sentences: what work was done, what was the plan vs reality]

## Learnings

### L1: [short title]
- **What we assumed:** [the original assumption]
- **What is actually true:** [what reality showed]
- **Evidence:** [test output, log, code path, specification, or external reference supporting what is actually true]
- **Why the assumption was wrong:** [root cause — missing info, wrong source, untested claim, etc.]
- **Class of error:** [category — e.g., "unverified external dependency", "single-case generalization", "missing interaction test"]
- **Artifacts to improve:**
  - [artifact type]: [specific file/skill/guideline] — [what to change]

### L2: [short title]
...

## Priority
- **Must fix now** (would cause same class of error again): [list]
- **Should fix soon** (improves quality): [list]
- **Nice to have** (minor refinement): [list]
```

### What Makes a Good Learning Entry

**Good:** Identifies the class of error and traces why the assumption existed
```
**Evidence:** Integration test log showing the live environment rejects the configured auth URL.
**Class of error:** Unverified external dependency
**Why wrong:** Auth endpoint URL was copied from outdated API docs.
Never verified against the live environment before writing the integration.
```

**Bad:** Just describes what happened
```
The auth URL was wrong. Fixed it.
```

## Artifact Types to Improve

Learnings can feed back into any of these:

| Artifact | Example improvement |
|----------|-------------------|
| **Design spec** | Fix wrong assumptions, add missing constraints, update diagrams |
| **Implementation** | Refactor patterns that caused bugs, add defensive checks |
| **Test plan / tests** | Add missing corner cases, new test categories |
| **Skills** | Add missing guidance, fix incomplete patterns, add warnings |
| **Coding guidelines** | New rules based on discovered pitfalls |
| **Process** | Change review checklist, add verification steps |

## Scope: Document Only

In this cycle, **Improve** means identifying and prioritizing candidate artifact or process changes for human approval. This skill produces the learning document; it does **not** apply those changes. Applying them is a separate, human-approved work phase.

The document should be concrete enough that someone can act on it later without needing additional context — but the agent's job here is to write, not to fix.

## Red Flags — You're Skipping the Learning

- "Tests pass, let's move on" — passing tests don't mean you learned nothing
- "I already fixed the spec" — fixing is not learning (see table above)
- "It was just a small thing" — small divergences reveal classes of errors
- "We don't have time" — skipping documentation makes the same class of error easier to repeat and rediscover
- "I'll remember for next time" — you won't. The next agent definitely won't
- Listing action items without explaining WHY each matters

## Common Mistakes

**Shallow learnings** — "The spec was wrong" is not a learning. "The spec was wrong because we copied the endpoint from outdated docs without verifying against the live system" is a learning.

**Missing the class** — Every specific error belongs to a class. If you can't name the class, you haven't reflected enough. "Wrong auth URL" is an instance; "unverified external dependency" is the class.

**Skipping skill/guideline improvement** — The easiest artifacts to overlook. If a skill led you astray or failed to warn you, that's a high-priority improvement.

**Over-scoping improvements** — The learning document identifies what to improve, not a full redesign. Keep improvements proportional to the learning.

## Quick Reference

1. Work phase done, reality diverged from plan
2. STOP — don't just fix and move on
3. Create learning document with structured entries
4. For each divergence: assumption -> reality -> evidence -> why wrong -> class of error -> artifact to improve
5. Prioritize: must-fix-now / should-fix-soon / nice-to-have
6. Present to human partner — they decide what to act on and when
