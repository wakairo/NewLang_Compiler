# P605/P634 historical proof fixture

`p634_historical_hash.unit` uses the original P605 proof commit
`2cca0c6118cdf725ee68b48e07fc566b29622230` and the exact header preimage
`190a401e2eaa7c2508370182247224eb53a300c4` from Draft17.46
`ceeb866f69a7cdd237edf4a7fc4124067d0bfe6b`. `manifest.json` records each
Git object and the fixed runner, manifest, source and oracle digests.

`p605.gitpack` contains only the proof commit, the trees needed for the
four proof paths, three proof blobs, and the later preimage blob. The
fourth proof blob is the existing P1492 vendored arithmetic file. To
reproduce the pack, feed the manifest's `pack_objects` keys, one per
line, to Git in a repository containing both pins.

```sh
jq -r '.pack_objects | keys_unsorted[]' tests/p634/history/manifest.json |
  git -c pack.compression=9 pack-objects --stdout \
    --no-reuse-object --no-reuse-delta --window=0 > p605.gitpack
```

The CTest creates its own temporary Git store offline. It reads the four
proof files back through the exact old commit and checks the original
SHA-256 values. It then supplies the fixed preimage and runner inputs to
the unchanged P1098 projection and P634 hash gate. Both the genuine case
and all original corruption cases run. The legacy arithmetic readback
resolves `HEAD` inside the fixture to the pinned P605 commit.

`p605_arithmetic_comparison.integration` now runs `tests/p605/run-current.py`
directly with the current `newlangc` and `p605_public_probe`, the existing six
frozen inputs and oracles, and P603 observation and native helpers. The
original P605 runner and manifests remain available to the historical fixture.
`p605_mutant_phase.unit` retains the separate P603 native phase checks.
