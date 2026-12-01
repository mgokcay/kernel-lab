# kernel-lab

Public repo: scripts, out-of-tree modules and experiments for the kernel study. Part of the kernel-workspace (`../../CLAUDE.md` applies too).

## Rules

- **Technical content only.** Code, scripts, technical READMEs. No progress notes, plans, decisions or personal write-ups; those go to `knowledge/` in kernel-workspace.
- **English** everywhere.
- Every source file starts with an SPDX line: `// SPDX-License-Identifier: GPL-2.0-only` in C, `# SPDX-License-Identifier: GPL-2.0-only` in shell.
- **Kernel C** follows `Documentation/process/coding-style.rst` (in the kernel-workspace: load the `kernel-coding-style` skill first) and must be clean under `../../upstream/linux/scripts/checkpatch.pl --strict --no-tree -f <file>`; build modules against `../../upstream/linux` (or its `O=` build dir) with `make -C <kdir> M=$PWD`.
- **Shell scripts** use `set -euo pipefail`, take paths from variables with sensible defaults (e.g. `KDIR`, `ROOTFS`), and must pass `shellcheck` if it is installed.
- Build outputs never get committed (see `.gitignore`).
- Push only `main` of this repo, and only when the user asks.
