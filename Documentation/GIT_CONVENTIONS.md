# Git Conventions

Rules for branches, commits, pull requests and releases. Every branch name,
commit message and PR in this repository must follow them.

## 1. Workflow: GitHub Flow

- `main` is always buildable and all tests pass on it.
- Every change is made in a short-lived branch created from the latest `main`.
- A branch is merged into `main` only through a pull request with green CI.
- PRs are merged with **Squash and merge**: one PR = one commit in `main`.
- The next PR is opened after the previous one is merged; PRs are not stacked.
- The branch is deleted after the merge.
- No direct commits to `main` (the only exception is the initial commit).

```
main ──●─────────────●─────────────●──── (tag v0.1.0)
        \           / \           /
         ●──●──●───●   ●──●──●───●
     docs/project-      feat/d3d12-
       foundation         device
```

## 2. Types

One shared list of types is used in branch names, commit messages and PR
titles.

| Type       | Use for                                                      |
|------------|--------------------------------------------------------------|
| `feat`     | New functionality visible to the player or developer         |
| `fix`      | Bug fix                                                      |
| `refactor` | Code change that neither adds a feature nor fixes a bug      |
| `perf`     | Performance improvement                                      |
| `test`     | Adding or changing tests only                                |
| `docs`     | Documentation only                                           |
| `build`    | Build system: CMake, presets, vcpkg                          |
| `ci`       | GitHub Actions workflows                                     |
| `asset`    | Adding or changing assets (models, textures, sounds, levels) |
| `chore`    | Anything else (configs, cleanup, tooling)                    |

## 3. Scopes

A scope names the module a change touches. It is optional in commit messages
but recommended. New scopes are added here when a new module appears.

| Scope      | Module                                           |
|------------|--------------------------------------------------|
| `core`     | Application loop, time, logging, utilities       |
| `platform` | Window, operating system events, gamepads (SDL3) |
| `input`    | Device state, actions and bindings               |
| `renderer` | Everything Direct3D 12, including shaders        |
| `physics`  | Movement and collision                           |
| `world`    | Levels: format, loading, landscapes, weather     |
| `game`     | Game rules: tanks, weapons, enemies, missions    |
| `audio`    | Sound and music                                  |
| `ui`       | HUD, menus, developer console                    |
| `editor`   | Level editor                                     |
| `tools`    | Scripts that make assets                         |

## 4. Branches

**Format:** `<type>/<short-description>`

- Lowercase, words separated by hyphens (kebab-case).
- 2–5 words, describes the goal of the branch.
- No issue numbers, no names, no dates.

**Examples**

```
feat/d3d12-device
feat/tank-movement
fix/turret-jitter-with-gamepad
build/cmake-vcpkg-setup
docs/project-foundation
```

## 5. Commits

**Format** ([Conventional Commits](https://www.conventionalcommits.org)):

```
<type>(<scope>): <summary>

<body>

<footer>
```

**Summary line**

- At most 72 characters, no period at the end.
- Imperative mood, lowercase after the colon: "add", "fix", "remove",
  not "added" or "adds".
  Test: *"If applied, this commit will **&lt;summary&gt;**"*.
- The scope may be omitted when a change spans many modules.

**Body** (optional for trivial commits, required otherwise)

- Separated from the summary by one blank line.
- Wrapped at 72 characters.
- Explains **what** changed and **why**, not how: the diff shows how.

**Footer** (optional)

- `Refs: #12` links an issue.

**Examples**

```
feat(renderer): report debug layer messages in the log

Route the messages of the Direct3D 12 debug layer to the logger so that
an invalid call is reported at once with its severity and text instead
of only appearing in the output window of the debugger.
```

```
fix(game): keep the turret aimed while the hull turns

The turret angle was stored relative to the hull, so turning the tank
moved the aim. Store it in world space and convert it when drawing.
```

```
docs: add git conventions
```

## 6. Pull Requests

**Title:** same format as a commit summary line. With squash merge the PR
title becomes the commit in `main`, so it must describe the whole branch.

```
feat(renderer): create the Direct3D 12 device and swap chain
```

**Description:** follow the template in
[`.github/pull_request_template.md`](../.github/pull_request_template.md).
It is filled in automatically when a PR is opened on GitHub.

| Section              | Content                                                    |
|----------------------|------------------------------------------------------------|
| **Summary**          | 1–3 sentences: what this PR does and why                   |
| **Changes**          | Bullet list of the notable changes                         |
| **How to test**      | Steps a reviewer follows to see the change working         |
| **Milestone**        | The milestone the PR belongs to, e.g. `0.1 Foundation`     |
| **Checklist**        | Build, tests, warnings, debug layer and docs confirmed     |

**Rules**

- One PR = one logical goal. If the description needs "and also…", split it.
- CI must be green before merging.
- The squash commit message body is the PR's **Summary** + **Changes**.

## 7. Versions and releases

**Scheme:** `MAJOR.MINOR.PATCH`

| Stage               | Versions                  | Meaning                           |
|---------------------|---------------------------|-----------------------------------|
| Development         | `0.1.0` … `0.12.0`        | One minor version per milestone   |
| Release             | `1.0.0`                   | The full game                     |
| After release       | `1.0.1`, `1.0.2`, …       | Bug fixes                         |
| New content         | `1.1.0`, `1.2.0`, …       | Features added after the release  |

- `0.10` comes after `0.9`: the numbers are counted and are not decimals. After the last
  milestone comes `1.0`.
- Fixes to a development milestone use a patch number: `0.3.1`.

**Releasing a milestone**

1. All milestone branches are merged into `main` and CI is green.
2. The last branch of the milestone also prepares the release:
   - the version in `project(... VERSION ...)` of the root `CMakeLists.txt` and
     an empty `SMALL_CALIBER_VERSION_SUFFIX` below it: the release workflow
     refuses a tag that does not match them;
   - 1–4 screenshots in `Documentation/Screenshots/v<version>/`, shown in the
     README, the newest version first;
   - `Documentation/ROADMAP.md` and the README mark the milestone as done.
3. An annotated tag is created on `main`:
   ```
   git tag -a v0.1.0 -m "Milestone 0.1: Foundation"
   git push origin v0.1.0
   ```
4. The pushed tag starts the release workflow, which builds and tests the
   game, packages it and creates a **draft** GitHub Release.
5. The draft gets the milestone name, a short changelog and screenshots, and
   is then published.
6. The first branch of the next milestone sets the next version and the suffix
   `-dev`.
