<!-- SPDX-License-Identifier: BSD-3-Clause -->
<!-- Copyright (c) 2026, OpenGRADD contributors -->
# Independent provenance review (checklist)

For a reviewer who has not read the two permitted reference projects (named in the OpenGRADD section of `doc/PROVENANCE.md` of the kit).

1. Read `doc/PROVENANCE.md` of the kit fully: what was read, when, and what was taken.
2. Check that every source file starts with the SPDX line and the copyright line, and that `LICENSE` is the BSD 3-Clause text.
3. Skim `src/` and `test/` for code that looks pasted rather than written for this project (foreign naming style, other
   copyright notices, unexplained constants or tables, comments in another voice).
4. Confirm the only items taken from the references are ideas about system behaviour (link flags, locking, hot-path rules,
   register calling convention), and that each also has an independent measurement in `FINDINGS.md` or a statement in `SPEC.md`.
5. Confirm no IBM header or text is present (OpenGRADD uses `OG_` names and Open Watcom's `os2.h`).
6. Record the result below (name, date, findings).

Result: ______________________
