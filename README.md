# Manx TT iPhoneOS build

Build code only. Runtime inputs go exclusively to `ajellia81-cmd/manx-tt-ios-private`. Unsigned results go exclusively to draft releases in `ajellia81-cmd/manx-tt-ios-private-delivery`. The standard public `macos-15` job is manual only.

The runner needs repository secrets `MANX_INPUT_READ_TOKEN` (input repository only, Contents read) and `MANX_IPA_WRITE_TOKEN` (delivery repository only, Contents write). Initialize the delivery repository with an empty documentation commit before creating its first draft release. Provide the approved private runtime ZIP's release asset ID and SHA-256 at dispatch. The ZIP layout is defined by `stage_inputs.py`.

`revd.patch` applies to model2recomp at `25515ef77dacfcfe728d0b5391c5d63717538e28`. Upstream notices apply. The workflow fetches the pinned GPL-3.0-or-later Supermodel audio sources at build time, retaining their license in the private build. No ROMs, generated game code or game binaries are in this repository.
