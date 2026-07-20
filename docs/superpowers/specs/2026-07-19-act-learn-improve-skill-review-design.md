# Act-Learn-Improve Skill Review Design

## Goal

Make the `act-learn-improve` skill internally consistent, evidence-oriented, and readable without Graphviz, while preserving its document-only scope.

## Changes

1. Replace the DOT decision diagram with an equivalent ASCII flowchart that includes revision after rejected human review.
2. Rewrite the frontmatter description to begin with `Use when` and contain trigger conditions only.
3. Define **Improve** as identifying and prioritizing candidate artifact changes; applying those changes remains a separate, human-approved phase.
4. Add an `Evidence` field to each learning entry so claims point to tests, logs, files, or external references.
5. Remove the unsupported claim that writing the document takes five minutes.

## Constraints

- Edit only `SKILL.md` during implementation.
- Preserve the existing trigger: use the skill only after meaningful divergence from a completed work phase.
- Preserve the structured learning document and the separation between documenting improvements and applying them.
- Do not rewrite unrelated wording solely to shorten the file.

## Validation

- Run the skill validator against the skill directory.
- Confirm `SKILL.md` contains no DOT code block or Graphviz syntax.
- Inspect the ASCII flowchart for both match and divergence paths, including the review-revision loop.
- Check the template includes evidence and remains consistent with the document-only scope.
