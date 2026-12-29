---
name: rimbreakers-character
description: Build or revise a RimBreakers 3D athlete from approved 2D character art. Use for portrait fitting, skinned hairstyles, clothing, body proportions and visual review in the Web renderer.
---

# RimBreakers character production

Work from the workspace root. Read private-docs/STUDIO.md and private-docs/REPOSITORIES.md. Check Web and its separate src/render checkout for branch and ownership. Follow the workspace cleanup rules on every machine and include them in worker briefs. Keep private references local unless authorized.

## Identify the player

Match the production ID to Art/Players/<id>/Profile.md, Figure.png, HUD and Dialogue. Compare the actual figure, neutral and ready faces, card poses, and any approved corrections. Record silhouette, part, tie, skin, brows, iris, asymmetry, compression coverage and signature colors. Describe left and right anatomically. Flag inferred heights. Visual fits do not set gameplay stats.

## Build in Web/src/render

- Check toon/pro/kits.ts, toon/roster.ts and toon/heads/index.ts together. Missing IDs can silently become Dani. Verify the actual returned body ID, portrait and signature palette. Keep team dye separate from permanent equipment. A model does not require adding an unapproved team, simulation ID or player rating.
- Use the continuous Val surface through toon/atelier/women.ts for matching portraits. One scale fits the head and eyes. Keep the eye contour and closing arc. Use WomanFit.lashes for thickness, wing and lowerFlick independently. Keep both rendered and unlit gaze working. Fit markings to the returned surface. Use toon/heads/men/portraits.ts for fitted male head planes, nose, lids and mouth. Check shadow colors and facial hair against the individual portrait.
- Build solid masses under the part and silhouette locks. Attach moving lengths at the actual tie with Fasten. Pick a chain in toon/heads/strands.ts by its rest path, shoulder and collar clearance. Inspect the exact motion on turns, takeoff and recovery. Keep fitted bands and glasses seated. Test skinned vertex travel relative to the skull, repeated ticks, and reset. A rotating rigid head alone proves no strand motion.
- Keep shoulder and hip sockets on the existing skeleton. Fit the jersey over the body and cuffs over the limbs. Compare Val in toon/atelier/tailor.ts and the material finish in toon/rig.ts. Review folded bindings, topstitching, side inserts, seams, waist gathers, shorts hems, socks, shoe panels and equipment. Check displaced normals and weights through raised arms, knee flexion and twisting. Review both signature and contrasting club colors.

## Review

From Web run the relevant toon/atelier, toon/heads and toon/pro tests with node --test, and the local TypeScript no-emit check. Use 3d/jerseyPreview.ts for the standing rig, createPaint for real materials and play/cast.ts for the gameplay path. Compare the same player against their reference in front and three-quarter views, at portrait scale and as a whole player. Verify all six slots and both camera modes. For pose or proportion work follow the studio phone and movement fixtures and independent review process. Identify any temporary visual substitutions in proofs. Never claim roster selection from a preview alone.

Keep named final evidence, remove your own scratch and intermediate captures, then verify cleanup. Commit named renderer paths separately from any Web pin. Report unresolved likeness, clipping, movement and integration gaps.
