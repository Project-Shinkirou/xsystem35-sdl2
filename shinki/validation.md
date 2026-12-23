# Candidate evidence

Producer implementation 50197f8b278bbee30be410626146fa317cbaf08d based on upstream 4cabebfdfe97a0aaeffc16acb2c3db112465f5a6. See README.md in this directory for coverage and build instructions.

- Windows x64, GCC 15.2, Ninja Release -j2, exclusive batch build lock. 159 upstream build steps followed by nine adapter compile and link steps. No system dependency installation. Local MSYS2 UCRT64 dependencies checked against repository SHA-256 metadata. Debugger disabled. Both SDL_mixer MIDI and PortMidi compiled.
- Candidate output under .local/dist. Standalone v2 core.json SHA-256 2a036c50dae7391f09f3eb130a2a76bde925073959b1b5cb8754af39ed6e48a7. xsystem35-win64.zip SHA-256 31852acb1c7376b1f4e417a1661243cd79fb0c0fcf8b127ef2a86a27ea5f4b3d. Verified CRC, 106 payload hashes, unique case-insensitive names and identical sidecar. Local build output excluded from Git.
- Extracted ZIP, PATH restricted to System32. check.exe loaded the DLL and reported shinki-emu-xsystem35 / system35 / 53484b4900040002 OK. SDL check passed RGBA, key, caption append and reset, dummy clock with 1536 stereo frames at 48000 Hz. The worker without its launch arguments exited 64 as intended. No game, speaker or audible MIDI evidence.
- Official ShinkiEMU-Manager-0.7.0-windows-x86_64.zip SHA-256 3495eeb6669e2269a9a814a8de15f4da84c974e88b32db8a824078da6e849b03 verified against release metadata. The unchanged executable reported 0.7.0. A negative headless check with an empty directory, --frames 1 and --audio-device nullaudiodevice returned SHINKI_EMU_GAME_ENGINE_UNRECOGNIZED for the ZIP. Source/Programs/shinki-emu-headless/src/lib.rs checks recognition before library load. No Manager session or installation success is inferred.
- E:\Games recursive *.ald search returned zero. 无样本，未做游戏实测。 No substitute game generated. Node syntax check passed for web-files.mjs. No non-Windows binaries or WASM package built.

Checkpoint: Windows module and transport validated separately. Manager integration requires central system35 family registration and directory detection. Validate with a matching lawful sample before claiming game support. Other platform and Worker gaps are listed in README.md.

## Source and package review

The checked Windows package maps to 50197f8b278bbee30be410626146fa317cbaf08d by build history and artifact comparison. The manifest has no embedded commit attestation. All 106 declared payload hashes and the detached manifest matched. The archive DLL and worker matched the locally linked files byte for byte.

| Payload | SHA-256 |
| --- | --- |
| shinki_emu_xsystem35.dll | 67667cf62005c959fd76c3ab178b9a41da00ae0c699f444983f8a2dba31df3b4 |
| xsystem35.exe | bfc22ef12b2f6cf42d9cfb8c9a8c97c12169da000e0fbbc059d41642488a282d |

The Manager integration owner separately confirmed Windows package installation and automatic core selection with the candidate family registration. The stock Manager 0.7.0 recognition boundary recorded above remains relevant. No game was launched. These checks establish neither gameplay compatibility nor audible playback.

At the earlier checkpoint, development revision 1c8d289517b9d1b8c30ab360922454dcc7dca74e changed frame readiness and added Worker code. It is outside this Windows source snapshot and needs another full Windows build. Its Linux ABI loader and SDL transport checks passed. Linux engine entry and mixer objects, Android arm64 entry, drawing, save and MIDI objects, and eight relocatable Web objects compiled. No complete Linux runtime package, Android Manager core, installable Web package or macOS build was verified.

### Source distribution scope

The adaptation changes are GPL-2.0-or-later, consistent with the notice in src/xsystem35.c. Preserve upstream notices and the separate licenses for microui and nanojpeg. The inherited MTLc3m font includes the Android Apache 2.0 notice. The current Mincho font uses the IPA Font License v1.0. The older Mincho OTF in upstream history has its own SIL Open Font License 1.1 notice. See licenses/, fonts/rename_font.py and the original history. The test directory contains upstream unit scenarios and their xsys35c inputs, documented in test/README.md. No local game, private save, SDK cache, new executable or runtime DLL is included in this source change. Any binary release needs its own dependency, corresponding source and font redistribution review.


## Cross-platform build record

The local Web package identifies source da80f413e58b99242ae0c1a9f3ad56770f8a7b63. The same producer sources were used for Linux. The Windows package above remains at 50197f8 and has not been rebuilt against these changes. See [platform checks](platforms.md) for dependencies, executed tests and remaining gaps.

| Local artifact | SHA-256 | Scope |
|---|---|---|
| shinki-emu-xsystem35-web.zip | b936e5cde067064b2c187c888ee312c752de0e2a6ffb7d47bfd4d0a28bfa0426 | 20 payload files, candidate distribution and Chrome Worker, automatic and saved family selection |
| xsystem35-linux-x64.zip | d69e7f0f9848975f6fb70b251af924c72a36744293b96ed5b968632d90ae5579 | Nine payload files, complete worker, ABI loader and SDL transport |
| Android libxsystem35.so | b71b853f91426c70962b3c478ee3abec3f3efda7509eefe9df2fbee9feed0519 | Upstream arm64 SDL_main only |

No game sample was available. No gameplay, MIDI playback, movie playback or save round trip was tested. Local binaries are excluded from this source branch.
