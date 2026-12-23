## What and why

## Checklist

- [ ] `sh tests/run_all.sh` passes
- [ ] `sh tests/run_static_analysis.sh` passes
- [ ] Tests added or updated for the behaviour change
- [ ] Parsing behaviour changed: `docs/grammar.md`, the oracle in `tests/vectors/gen_vectors.py`
      and the regenerated CSV are updated
- [ ] Public API changed: `sh tests/api_inventory.sh --update` run and the diff explained
- [ ] `CHANGELOG.md` updated (with a **Migration** note if behaviour or installed layout changed)
- [ ] Version impact (patch / minor / major, see `docs/stability.md`):
- [ ] Any new suppression is registered in `docs/project/engineering-policy.md` with a rationale
