# The Ninth Light

- Website project ID is `the-ninth-light`. For a release, push or site update, read `D:\RetroComputerist\Website\PROJECT-UPDATE-WORKFLOW.md` and follow the site repository instructions.
- Keep the original release in `release/`, the three reference files in `DOS/` and the V8CAL source in `Player/` intact. Generate rebuilds in `build/`. Use a new name for a different player or disk.
- Preserve the original bytes of assembly sources, data files and disk images. Use `python -B build.py --verify` to check the master and `python -B build.py` to test a rebuild.
- Keep camera originals in `media/incoming/` out of Git. Review and select publication stills separately.
- Maintain `docs/PROJECT_STATUS.md` in fewer than 60 lines. Keep its five short sections, with dated direction changes at the bottom. Record meaningful results and decisions there.
