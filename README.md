# Misc Textures Fix

A [Geode](https://geode-sdk.org) mod for Geometry Dash. Fixes the overlapping layout in the settings menu caused by Texture Loader's **Textures** button, replacing it with a small round **T** button on the corner of the settings popup.

Requires [Texture Loader](https://github.com/geode-sdk/textureldr).

## Repo layout

```
.github/workflows/build.yml   builds the mod and publishes a release on every push to main
mod/                          the mod itself
  mod.json                    mod metadata
  CMakeLists.txt              build configuration
  about.md                    long description shown on the Geode mod page
  changelog.md                changelog shown in Geode and in releases
  src/main.cpp                source code
```

## Building

Pushing to `main` builds the mod with GitHub Actions and attaches the `.geode` file to a new release.
