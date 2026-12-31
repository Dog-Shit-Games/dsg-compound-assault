# DSG Compound Assault

Use the [GitHub Project](https://github.com/orgs/Dog-Shit-Games/projects/2/views/2)
to coordinate work and repository issues to record scope, decisions and evidence.
Read the [implementation brief](README.md) and [tracking issue #1](https://github.com/Dog-Shit-Games/dsg-compound-assault/issues/1)
before choosing work. Follow the operator's explicit task and authorization limits.

## Server administration

For mission or arena changes on a deployed server, follow
[SERVER-ADMIN.md](SERVER-ADMIN.md). Edit the active instance's
`DSG-Compound-Assault.json` and preserve unrelated settings. The repository
template and arena catalog serve as references for these tasks.

## GitHub CLI and operator authentication

Use `gh` for GitHub operations, including issues, Projects, pull requests and CI.
Use `gh api` for REST or GraphQL operations that lack a dedicated command.
Use Git for local branches, commits and pushes. Run these PowerShell commands
from the repository root to check the active account and target.

```powershell
$owner = 'Dog-Shit-Games'
$repo = "$owner/dsg-compound-assault"
$project = 2
gh auth status --hostname github.com
gh repo view $repo --json nameWithOwner,defaultBranchRef
gh project view $project --owner $owner --format json --jq '.title'
```

Expect the organization project named **DSG Compound Assault**. Check the
account, repository and project before writing. Never create a replacement
project or repository to work around an access failure.

- If signed out, run `gh auth login --hostname github.com --web`. If the
  current login lacks Projects write access, run
  `gh auth refresh --hostname github.com --scopes project`. Request only
  the permissions needed for the task.
- **Ask the operator to handle every authentication code and approval.**
  Give the operator the GitHub verification URL and the temporary device
  code displayed by the CLI in the private session. Keep the CLI running
  while they enter the code, sign in, complete MFA and approve access.
  Never enter codes on their behalf or ask them to send passwords, MFA
  codes, recovery codes or tokens back to you.
- Keep credentials and codes out of files, logs, commits, issues and PRs.
  Never print the token. If the device code expires, restart the flow and
  give the operator the new code. Verify access again with the failed
  read operation. For organization restrictions, report the specific
  permission needed. Continue independent local work while waiting.

## Choose and coordinate work

1. Read the assigned issue, comments and linked PRs. For an authorized
   queue, select unclaimed **Ready** issues by dependency, milestone and
   priority (P0 first). Check for existing work before starting. Issue #1
   tracks the release and is separate from implementation tasks.
2. Keep issue #4 as the M0 gate. Require a clean rebuild, packaged terrain
   and evidence that the world loads in DayZ before advancing to dependent
   milestones. A successful build alone cannot establish playability.
3. If authorized work has no matching issue, search first, then create a
   scoped issue with testable acceptance criteria. Link it to #1, set the
   native milestone, add it to the project and populate Priority,
   Workstream and Acceptance. Use the existing field options.
4. Move the selected item to **In Progress** when work starts. Use a focused
   branch from current `main` and include the issue number in the branch
   name. Preserve existing work. Record material scope changes and decisions
   in the issue.

### CLI examples

Reuse the variables above. Replace the example issue number with the selected
issue. Check that the list covers the full queue and raise the limit if needed.

```powershell
$number = 2
gh issue view 1 -R $repo --comments
gh issue view $number -R $repo --json title,body,comments,assignees,milestone,state
gh pr list -R $repo --state open --limit 100
$items = gh project item-list $project --owner $owner --limit 100 --format json | ConvertFrom-Json
$items.items | Select-Object status,priority,title
$matchesForIssue = @($items.items | Where-Object {
    $_.content.type -eq 'Issue' -and $_.content.repository -eq $repo -and $_.content.number -eq $number
})
```

If the issue is missing, verify the list is complete, then run
`gh project item-add $project --owner $owner --url "https://github.com/$repo/issues/$number"`
and reload the items. Project item IDs differ from issue numbers. Resolve
field and option IDs live. Run this example only when starting the issue.

```powershell
if ($matchesForIssue.Count -ne 1) { throw 'Expected one project item' }
$projectId = gh project view $project --owner $owner --format json --jq '.id'
$fields = gh project field-list $project --owner $owner --format json | ConvertFrom-Json
$field = $fields.fields | Where-Object name -eq 'Status'
$option = $field.options | Where-Object name -eq 'In Progress'
if (!$projectId -or !$field.id -or !$option.id) { throw 'Check project fields' }
gh project item-edit --project-id $projectId --id $matchesForIssue[0].id --field-id $field.id --single-select-option-id $option.id
```

Use the same lookup for other single-select fields. Read back each update.
If a write times out, check GitHub before retrying to avoid duplicates.

## Review, verification and handoff

- Keep changes small and independently testable. Follow `Dog-Shit-Games/dsg-design`
  before custom asset work. Separate portable tests from Windows and DayZ
  integration checks. Prefer headless runs. Graphical tests must run windowed
  on the secondary monitor without taking focus or input from the primary.
  Defer and report the test if that cannot be guaranteed.
- Use `gh pr create` and link the issue. Use `Refs #N` for partial work and
  `Closes #N` only when the PR satisfies the entire issue. Include commands,
  results, evidence and deferred tests. Move to **In Review** when the full
  change is ready for review.
- Check `gh pr checks` and review feedback on the current head. Require
  passing available CI and independent review for significant changes.
  Resolve substantive findings and rerun affected checks. Merge only when
  authorized. A review comment alone is not formal approval.
- For a blocker, set **Blocked** and record the failure, reproduction steps
  and what will unblock it. Keep Acceptance **Pending** during normal work.
  Use **Deferred** for outstanding validation and explain what remains.
- After merge, verify the issue and board state. Mark **Verified** and
  **Done** only when all acceptance criteria have evidence. Keep partial
  issues open and return them to **Ready** if work pauses without a blocker.
  Update #1 as milestones change. Report issue and PR links, checks,
  outstanding work and blockers to the operator.
