# AI Level Builder (Geode mod)

Press **;** in the level editor (or click the **AI** button, top-left) to open the builder.
Type an idea ("neon city with a ship section and lots of symmetry"), drag the **Detail** slider
(or type an exact number in Settings), hit **Build!**.

## Two modes (button in the popup, or the Mode setting)
- **Build new level**: the AI makes a whole level from your idea.
- **Decorate existing layout**: build your layout first, then press ; and the AI only adds
  non-solid deco around it. Your gameplay objects are never changed. Set "Decorate scope" to
  decorate just your selection or the whole level. This mode needs your Deco object IDs set.

## You need your own API key
The AI runs through an API you pay for (Anthropic, OpenAI, OpenRouter, ...).
Put the key in Settings -> AI Level Builder -> API key. It's stored in plain text locally.
Bigger Detail = more requests = more cost. Start around 100-200.

## Build (Windows)
1. Install Geode + Geode CLI, Git, CMake, Visual Studio 2022 Build Tools (C++ workload).
2. `geode sdk install` then `geode sdk install-binaries`
3. Edit `mod.json`: change `id` and `developer`.
4. In this folder: `geode build`

## Notes
- Everything the AI places is selected afterwards: press Delete to remove it, or move it.
- No undo is registered. Save/copy your level first.
- AI levels are NOT guaranteed beatable. Always playtest.
- The built-in ID palette only has well-known gameplay objects. For deco, put your favorite
  non-solid deco IDs in "Deco object IDs".
- If a hook fails to compile (Geode versions differ), check the signature in the SDK's
  `bindings` for `CCKeyboardDispatcher::dispatchKeyboardMSG` and `Popup`.
