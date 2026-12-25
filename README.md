# rimbreakers-core

Native 3v3 engine, AI and shared configuration for Rim Breakers. See the
[local repository guide](REPOSITORIES.md) for product boundaries and setup.

**[Play Rim Breakers 3D](http://127.0.0.1:5173/)** · [Renderer and QA entry points](Web/RENDERING.md)

The root page is the main game. Toon is an experimental spectator viewer. The 2.5D court renderer is retired.

**RIMBREAKERS 3v3** · [Movement transitions](Art/Motion/FlowReview/Capture/Transitions/Index.html) · [Action list](Art/Motion/FlowReview/Capture/Coverage.md) · [Review and refresh](Art/Motion/FlowReview/Capture/Transitions/README.md)

Open **Movement transitions** from the T3 Games project scripts to refresh the local manifest before viewing it.

## Models

Models are Python scripts run by Blender. You don't build them by hand in the GUI.

```
art/blender/models/<name>.py   the model: a build() function (edit this)
art/blender/lib/t3kit.py       shared helpers: box(), material(), previews, export
art/source/<name>.blend        built Blender file (open it to inspect or tweak)
assets/models/<name>.glb       exported model for the game engine
art/previews/<name>_*.png      front / side / top / 3-quarter renders
```

Build one with `build-model <name>` from this folder, for example `build-model example_crate`.
Add `--no-preview` to skip the renders.

Conventions: 1 unit = 1 metre, Z up in Blender (the .glb export converts to Y up), -Y is the front,
and the model sits on the ground at the origin.

Edits made by hand in a `.blend` file are overwritten on the next build of that model. Put changes in its script.
