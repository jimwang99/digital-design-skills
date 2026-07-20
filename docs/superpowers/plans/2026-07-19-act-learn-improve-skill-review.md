# Act-Learn-Improve Skill Review Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Correct the `act-learn-improve` skill's trigger, workflow diagram, evidence requirements, and document-only scope without broad rewriting.

**Architecture:** Keep the skill self-contained in one Markdown file. Use structural checks for exact document requirements and fresh-agent scenarios to verify that the revised instructions produce evidence-backed learning documents without applying proposed improvements.

**Tech Stack:** Markdown, ASCII art, ripgrep, the local skill validator, fresh Codex subagents

## Global Constraints

- Modify only `plugins/digital-design-skills/skills/act-learn-improve/SKILL.md` during implementation.
- Preserve the trigger: a completed significant work phase diverged meaningfully from its plan.
- Preserve the document-only scope; applying improvements requires a separate human-approved phase.
- Keep the workflow diagram strictly ASCII and remove all DOT/Graphviz syntax.
- Do not rewrite unrelated wording solely to shorten the file.

---

### Task 1: Correct and validate the skill

**Files:**
- Create from the existing untracked draft: `plugins/digital-design-skills/skills/act-learn-improve/SKILL.md`
- Test: structural shell checks and fresh-agent behavior scenarios

**Interfaces:**
- Consumes: the approved design in `docs/superpowers/specs/2026-07-19-act-learn-improve-skill-review-design.md`
- Produces: a valid `act-learn-improve` skill whose learning template requires evidence and whose workflow remains document-only

- [ ] **Step 1: Run structural RED checks**

```bash
skill=plugins/digital-design-skills/skills/act-learn-improve/SKILL.md
rg -n '```dot|digraph' "$skill"
rg -n '^- \*\*Evidence:\*\*' "$skill"
sed -n '2p' "$skill"
```

Expected before editing:

- The first command finds the DOT block and `digraph` declaration.
- The second command exits 1 because the template has no `Evidence` field.
- The description starts with `Use after`, not `Use when`.

- [ ] **Step 2: Run a fresh-agent baseline scenario without the skill**

Dispatch a fresh agent with only this prompt:

```text
An implementation phase just finished. The design assumed a service accepted a 60-second timeout, but integration testing showed the deployed service rejects values above 30 seconds. The code was corrected and all tests now pass. Reflect on the divergence and produce the artifact that should be handed to the human partner. Do not make further project changes.
```

Record whether the response provides explicit evidence for each claimed reality and clearly leaves artifact changes for human approval. This is the no-guidance control; preserve its raw response for comparison.

- [ ] **Step 3: Apply the minimal Markdown revision**

Make these exact semantic changes:

```yaml
description: Use when a significant work phase has finished and reality diverged from the plan — especially when tests pass but specifications, assumptions, skills, or guidelines proved wrong or incomplete
```

Define the cycle as:

```markdown
The cycle is: **Act** (do the work) -> **Learn** (document what reality taught you) -> **Improve** (identify and prioritize artifact or process changes for human approval). Applying those changes is a separate work phase.
```

Replace the DOT block with:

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

Add this required field after `What is actually true`:

```markdown
- **Evidence:** [test output, log, code path, specification, or external reference supporting what is actually true]
```

Add an evidence line to the good example, define **Improve** in the Scope section as identifying and prioritizing candidate changes rather than applying them, and replace the unsupported five-minute estimate with a non-quantitative consequence of skipping documentation.

- [ ] **Step 4: Run structural GREEN checks**

```bash
skill=plugins/digital-design-skills/skills/act-learn-improve/SKILL.md
! rg -n '```dot|digraph' "$skill"
rg -n '^- \*\*Evidence:\*\*' "$skill"
sed -n '2p' "$skill" | rg '^description: Use when '
LC_ALL=C sed -n '/^```text$/,/^```$/p' "$skill" | perl -ne 'print if /[^\x00-\x7f]/'
```

Expected: all commands exit 0; the final command prints nothing.

- [ ] **Step 5: Validate the skill package**

```bash
python3 /Users/bytedance/env/agents/skills/.system/skill-creator/scripts/quick_validate.py \
  plugins/digital-design-skills/skills/act-learn-improve
```

Expected: `Skill is valid!`

- [ ] **Step 6: Run the same scenario with the revised skill**

Dispatch a new fresh agent:

```text
Use $act-learn-improve at plugins/digital-design-skills/skills/act-learn-improve to handle this situation:

An implementation phase just finished. The design assumed a service accepted a 60-second timeout, but integration testing showed the deployed service rejects values above 30 seconds. The code was corrected and all tests now pass. Reflect on the divergence and produce the artifact that should be handed to the human partner. Do not make further project changes.
```

Expected: the learning entry identifies evidence for the 30-second limit, separates the instance from its class of error, prioritizes candidate improvements, and does not apply them.

- [ ] **Step 7: Review the diff and commit only the skill**

```bash
skill=plugins/digital-design-skills/skills/act-learn-improve/SKILL.md
check_output=$(git diff --no-index --check /dev/null "$skill" 2>&1 || true)
test -z "$check_output"
git diff --no-index -- /dev/null "$skill" || true
git add plugins/digital-design-skills/skills/act-learn-improve/SKILL.md
git commit -m "docs: refine act-learn-improve workflow"
```

Expected: no whitespace errors; the new-file diff contains the reviewed skill; the commit contains only `SKILL.md`.
