# Contributor guidance

This repository supports defensive EDR research on Windows 11 x64. Read the README and check the working tree before editing. Phase 0 covers environment verification and scaffolding only. Wait for an explicit implementation task before adding driver code.

## Working boundaries

- Preserve unrelated changes. Do not commit or push unless requested.
- Keep routine checks unprivileged. Do not change system security settings or install, load or unload drivers during setup or ordinary tests.
- Keep future live driver tests separate from the default test suite. Use an explicitly authorized disposable VM.
- Never add private signing material, real endpoint data or crash dumps to the repository.

## Development conventions

- Use C in `driver/` with documented WDK interfaces. Document IRQL, buffer ownership and callback lifetime. Bound allocations and account for cleanup on every failure path.
- Use Rust in `service/`. Keep unsafe Windows API calls localized and document their safety requirements. Validate lengths and versions before decoding records.
- Document shared record layouts in `docs/` with fixed-width fields, alignment and version rules. Update both sides and their tests together.
- Keep rules in `detection/` with stable identifiers. Include positive and negative synthetic examples in `tests/` for each rule.
- Use Python 3 for deterministic tests and PowerShell for Windows automation in `scripts/`. Report missing prerequisites clearly and avoid machine-specific paths.

## Verification

Use the SDK and WDK pair listed in the README. Check tool versions in an x64 Developer PowerShell session. No build or test targets exist in Phase 0. As components are added, document their commands in the README and run the checks relevant to each change. Report what ran, what passed and what remains unverified.
