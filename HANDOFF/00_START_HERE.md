# ALBEDO QUINTESSENTIAL SYNTH — COMPLETE DEVELOPMENT HANDOFF

**Handoff revision:** 2026-12-01  
**Target:** Windows x64 CLAP + VST3, JUCE 8 / WebView2, Bitwig Studio.  
**Built version:** Albedo CP66 Experimental 1.0.66.  
**Exact compiled source commit:** \`ec9141397bb64282e65fee1cb575cbfd10e38f38\`.  
**Source branch:** \`albedo/cp66-wolfram-preset-arp\`.  
**Successful native Windows CI:** [run 46156443507](https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507), **completed successfully**, all 75 job steps successful, 2026-11-28.  
**CP66 preset generation QA:** [run 46156106142](https://github.com/uill12/Plugins-VST-s/actions/runs/46156106142), passed.  
**Published binary archive:** [CLAP + VST3, artifact 15268207587](https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15268207587), experimental.  
**User-confirmed stable rollback:** CP64R1, commit \`b614eea22173e0db984e0a37e030240b487daed3\`, branch \`albedo/cp64r1-windows-ci-verified\`.  
**Predecessor:** CP65R1 Bioluminal Atlas, not independently user-approved as the stable baseline.

> **State distinction:** CP66 *is compiled and Windows-CI verified*. That does not establish that its new 192 timbres are all perceptually distinct, studio-ready, or free from stuck notes under the user's Bitwig/ASIO4ALL hardware conditions. Do not promote it over CP64R1 without those checks.

## Read in this order

1. \`00_START_HERE.md\` — exact source/build state, recovery, links, caveats.
2. \`01_REQUIREMENTS_AND_METHODS.md\` — authoritative creative brief, proprietary methods, historical corrections.
3. \`02_ARCHITECTURE_PARAMETERS_GUI.md\` — DSP, note ownership, instrument roles, GUI mapping, parameter contract.
4. \`03_REPRODUCIBLE_BUILD.md\` — dependencies, source reconstruction, input artifacts, build/test recipe.
5. \`04_QA_RELEASE_ROLLBACK.md\` — verified evidence vs unverified audio, failure modes and promotion gate.
6. \`05_FILES_AND_EXTERNALS.md\` — package inventory, license constraints, plugin/tool references.
7. \`CONTINUE_IN_NEW_CHAT.md\` — precise continuation prompt with immutable references.
8. \`SOURCE_LOCK.json\` — machine-readable immutable source and CI/artifact identifiers.

## Exact-source layers

- \`SOURCE/REPOSITORY_AT_COMPILED_SHA/\`: full tracked GitHub checkout archived from the *exact compiled source commit*, including base-source archive, source reconstruction patches, native JUCE/HTML GUI, tests, metadata, workflows, historical documentation, RGNES standards, and source acquisition scripts.
- \`EXTERNAL/CP51_VERIFIED_INPUT/\`: the original selected 192-program input used by the build (five metadata files), downloaded from run 44835756139.
- \`EXTERNAL/CP66_FINAL_PRESETS/\`: final 192 post-generation JSON preset vectors, source/quality audits and provenance captured from the successful Windows run.
- \`EXTERNAL/CP66_RECONSTRUCTED_DSP/\`: reconstructed native DSP source artifact from that run; useful for inspection, but the complete source rebuild still follows the workflow reconstruction stages.
- \`EXTERNAL/CP66_WINDOWS_BINARIES/\`: successful CLAP/VST3 package and its SHA256SUMS, PE64 binaries, VST3 module metadata and experimental QA provenance.
- \`EXTERNAL/QA/\`: automated Windows QA outputs. Their filenames retain historical checkpoint names where the workflow does.
- \`HANDOFF/\`: the current technical documentation with cross-links and explicit known limitations.

If any \`EXTERNAL/\` directory is absent, **do not infer successful inclusion**: use the individual GitHub artifact links listed in \`05_FILES_AND_EXTERNALS.md\`. Repository source alone remains sufficient to reproduce binaries provided pinned external dependencies and historical input artifacts are available. Never substitute another sample/archive silently.

## Important provenance corrections

- CP66's source audit from before compilation says CI was pending. That record is historically accurate **at the moment it was authored**, but its CI status is superseded by the successful 2026-11-28 run identified above. Its warnings about auditory validation remain valid.
- \`Albedo-JUCE-Native/Metadata/PLUGIN_IDENTITY.json\` still contains earlier CP34 version/variant provenance; **not** the authoritative CP66 runtime version. Use current \`Albedo-JUCE-Native/CMakeLists.txt\` (\`1.0.66\`), the package QA JSON and actual compiled VST3 \`moduleinfo.json\` for CP66.
- Historical \`CHECKPOINTS/ALBEDO_CP66_WOLFRAM_BALANCE_PLAN.md\` includes intermediate rules superseded by later user corrections. The quality-first principle in \`01_REQUIREMENTS_AND_METHODS.md\` is authoritative.
- CP49/CP51 \`AlbedoShapeAudition\` 18,336-pair QA is a passed *automated output-comparison* checkpoint; it must not be presented as an independent complete perceptual audition of every newly generated CP66 endpoint.
- \`CP66_Registered_Range_Normalization_QA.json\` records **181 corrected values in 169 presets** before the final native bank was emitted, as confirmed in generation run 46156106142.

## Immediate continuation contract

1. Preserve CLAP/VST3 IDs, native host program index, 192 preset slots, useful category browser and source licenses.
2. Verify the actual archived Windows package and inspect \`SHA256SUMS.txt\`. Never claim personal in-DAW audition from CI alone.
3. Perform CP66-specific listening and render QA for every final preset, across register/velocity/dynamics. Rebuild weak instruments by generating different high-quality possibilities, not by filtering names or maximizing random variation.
4. Isolate and test first-note-after-idle stuck notes, arp on/off at 110 BPM 1/16, 88.2 kHz, ASIO4ALL short buffers, 12-voice chords, host tempo/signature, GUI input and preset switching.
5. Keep RGNES Full DAW Engineer standards and the existing original Albedo aesthetic; no unsolicited redesign, UI page reload or loss of WebView2/native equality.
6. Create a separate experimental checkpoint on a new branch. Never overwrite the user-confirmed CP64R1 rollback or claim CP66 as final unless approved.

**Source:** https://github.com/uill12/Plugins-VST-s/tree/ec9141397bb64282e65fee1cb575cbfd10e38f38  
**CI:** https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507

