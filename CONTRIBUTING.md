# Contributing

Enable the local pre-commit guard with `git config core.hooksPath .githooks`.
It checks files before committing; CI repeats it. Do not bypass it to add private
materials, and review new binary/data assets separately.

Keep board ownership in `boards/`, shared platform configuration in `platform/`
and product/security policy in the relevant firmware module. Source overlays
must fail on missing/ambiguous anchors against pinned dependencies.

Build affected targets, run `python tests/run_issuance_core_tests.py` after the
target Crypto dependency is resolved, and run `python scripts/check_public_tree.py`.
Describe physical evidence separately from compilation or synthetic tests.
Never flash another board's package or claim physical validation from a build.

Preserve application/issuance/filesystem boundaries, UID binding, rollback and
signature verification. Use approved hardware entropy. Keep protocol objects
and cryptographic scratch off constrained task stacks unless explicitly bounded.
No arbitrary CLI/private-key export or ordinary waveform editing is introduced
as a side effect of a business change.

Do not commit hardware CAD/PCB/manufacturing/OEM material, actual seed manifests,
private keys, credential exports, operational databases or internal test logs.
Only synthetic public fixtures are allowed. Keep dependency notices and provenance.

AGENTS.md, agent.md and other assistant instructions/configuration stay local.
Do not add them to public source, including under nested directories.

Original MioHere contributions use MIT; contribute only material you may license.
