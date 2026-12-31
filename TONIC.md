# Tonic fork

This fork starts at upstream `v1.11.0` (`0bcf5076a130d04273aa3d57ebe2da6e34c6071a`). It carries Tonic's material assignment and ownership API, material ABI detection, Android JNI/GC safety changes, and offscreen animated WebP export with parallel frame encoding. It bundles Google Filament **1.77.3** (commit `d852e34cd5629a6f3851d613dcd17aa0ffd025a2`, material version 77) instead of upstream's engine (material version 68), with the wrapper's multi-instance Animator extension (`package/filament_animator_feat.patch`) and ASTC support for KTX2 textures (`tools/filament-engine/*astc*.patch`) applied on both platforms. The package keeps the name `react-native-filament` so existing imports, autolinking, and native module names remain compatible.

WebP export uses a dedicated engine and worklet context. Its native wrappers link libwebp 1.6.0: CocoaPods resolves it on iOS, while Android CMake downloads and verifies the pinned source archive before compiling it. Consuming applications must rebuild their native binaries to use these APIs.

## Building the engine

Git tracks the engine headers (`package/{android,ios}/libs/filament/include`) but not its libraries.
`tools/filament-engine/build.py` builds them from a pinned source checkout outside this repository:

```sh
git clone --branch v1.77.3 --depth 1 https://github.com/google/filament.git /path/to/cache/filament
python3 tools/filament-engine/build.py android --source /path/to/cache/filament \
  --ndk /path/to/android-ndk-r29 --host-tools /path/to/filament-v1.77.3-mac.tgz \
  --cmake-bin /path/to/android-sdk/cmake/3.22.1/bin --output /path/to/engine-android
python3 tools/filament-engine/build.py ios --source /path/to/another/filament-checkout \
  --cmake-bin /path/to/android-sdk/cmake/3.22.1/bin --output /path/to/engine-ios
```

Inputs: [Android NDK r29](https://dl.google.com/android/repository/android-ndk-r29-darwin.zip)
(`29.0.14206865`), Filament's [official 1.77.3 macOS host tools](https://github.com/google/filament/releases/download/v1.77.3/filament-v1.77.3-mac.tgz)
(SHA-256 verified by the script) for Android material compilation, CMake 3.22.1 with Ninja, and Xcode.
The script verifies the commit, applies the tracked patches and rejects any other source change.
Android builds `arm64-v8a`, `armeabi-v7a`, `x86` and `x86_64`; iOS runs Filament's own release build
(`build.sh -i -p ios -s -l release`, the flags of Google's iOS release workflow) for device arm64 and
simulator arm64/x86_64 XCFrameworks. Use separate source checkouts per platform (or build sequentially).
Each output `filament/` tree ships the same library set as upstream 1.11.0 and a `tonic-engine.json`
recording the inputs and the SHA-256 of every file. Replace the tracked `include` trees with the
built ones whenever the engine changes; the release builder requires them to be identical.

KTX2 textures stay ASTC in GPU memory where the device supports it, and fall back to ETC2, DXT5 or uncompressed.
`astc-support.patch` has Google's fixes from 1.79 and 1.81 (google/filament#10599 and #10758), so drop those on the upgrade to 1.81. It also keeps linear ASTC off the HDR profile on Apple GPUs before Apple6, which don't have it. Google's code still does that.
`ktx2-astc.patch` makes gltfio ask for ASTC first.
The wrapper loads KTX2 textures from buffers too, not only those inside a model (`RenderableManagerImpl::createTextureFromBuffer`).
Textures from buffers are read with their mipmaps and with anisotropy, so give a KTX2 file its mipmaps: without them it flickers when it is small on the screen.

`build.py web` builds the same engine for browsers, for apps that also render on the web. It takes `--host-tools` like Android and
`--emsdk`, a folder with Emscripten 5.0.4, and writes `filament-1.77.3-web.tgz`. The package doesn't contain it: attach it to the release.

## Packaging a release

Use Node 22 and npm 11. Commit the reviewed source and release tool changes, then run:

```sh
node tools/package-release/build.mjs /tmp/tonic-filament-release \
  --android-engine /path/to/engine-android/filament --ios-engine /path/to/engine-ios/filament
```

The builder downloads the official `react-native-filament@1.11.0` npm tarball, verifies its pinned SHA-512 integrity, replaces its bundled Filament with the verified engine trees, overlays tracked fork package files, regenerates JavaScript and declarations with Bob using locked tool dependencies, and creates an npm-compatible tarball plus SHA-256 sidecar. It never copies an application's installed package. bullet3 libraries come unchanged from the upstream release; C++/Java/Objective-C wrapper changes compile in the consuming app.

The tarball contains `TONIC-PROVENANCE.json` recording the upstream archive, the fork commit and each engine's build record (its full file manifest ships as `{android,ios}/libs/filament/tonic-engine.json`). The builder rejects a dirty checkout by default. Use `--allow-dirty` only for pre-commit review and rebuild after committing; release only a build with `dirty: false`. No timestamp is written into provenance. The builder rejects an engine whose files differ from its manifest, that was not built from the pinned commit with the tracked patches, or whose headers differ from the tracked headers, and verifies the packed native files after packing.

Create tag `v1.11.0-tonic.13` at the packaged commit and upload `react-native-filament-1.11.0-tonic.13.tgz`, its `.sha256` file and the browser engine `filament-1.77.3-web.tgz` as GitHub release assets. Point the app dependency at that exact release asset URL and commit its Yarn lockfile checksum. Never replace an existing release asset: increment the Tonic version and publish a new release for every change.

Do not use a direct Git dependency: upstream tracks neither native static libraries nor generated JavaScript. Its prepare hook requires the larger Bun/submodule development workspace. The release tarball contains everything the app needs and requires no install-time native build scripts.

## Apple file loader regression test

On macOS, compile `tools/tests/apple-file-loader.mm` with `xcrun clang++`, C++17, ARC, and the Foundation framework, then run the resulting executable. It exercises the production file loader against real file URLs containing spaces, Unicode, and literal percent escapes, plus ordinary and missing files.

## Threading contract

Filament's engine is single-threaded. The fork keeps every engine mutation and destruction on the engine's render thread:

- Only the render thread destroys a SwapChain or removes a frame listener. `SwapChainWrapper.isValid` turns false once native code has destroyed the swapchain, and native `beginFrame` checks the same state.
- JS releases resources through the worklet context (`useDisposableResource`/`withCleanupScope` with a `workletContext`), so releases run in FIFO order after jobs already queued for that context.
- Fire-and-forget worklet jobs go through `runOnWorkletContext`, which reports errors to the scene's `onError` handler, or as fatal when there is none.
- On Android, `JDispatcher` runs jobs outside its queue lock, so posting work never waits on the current render job. The Android surface is released only after the engine has destroyed its swapchain and flushed.

## Choreographer race test

`tools/tests/choreographer-race.cpp` links the real `RNFChoreographer.cpp`, `RNFListener.cpp` and `RNFListenerManager.h` with only the platform start/stop faked. It checks that:

- no frame is delivered after `stop()`;
- listeners may remove themselves, or add new listeners, during a frame;
- frames keep running while other threads add, remove and destroy listeners, call `removeAllListeners()` and toggle `start()`/`stop()`;
- `stop()` called from inside frames races `start()`/`stop()` from another thread without the running flag and platform state getting out of step. Build and run it under ThreadSanitizer on macOS, with `RN` pointing at an installed `react-native` package (for the JSI sources):

```sh
xcrun clang++ -std=c++17 -fsanitize=thread -g -O1 -Ipackage/cpp -I"$RN/ReactCommon/jsi" \
  tools/tests/choreographer-race.cpp package/cpp/RNFChoreographer.cpp package/cpp/RNFListener.cpp \
  package/cpp/jsi/RNFHybridObject.cpp package/cpp/jsi/RNFWorkletRuntimeRegistry.cpp "$RN/ReactCommon/jsi/jsi/jsi.cpp" \
  -o /tmp/choreographer-race && /tmp/choreographer-race
```

It must print `All choreographer tests passed` with no ThreadSanitizer warnings.

## Maintenance

Submit generally useful fixes upstream as separate changes. On an upstream upgrade, compare the fork commits against the new release, remove merged fixes, update the pinned npm version and integrity in the builder, and rerun Android/iOS app validation. On a Filament upgrade, update the pinned commit in `tools/filament-engine/build.py` and the release builder, port the Animator and ASTC patches, bump the `filament` submodule, rebuild both engines and replace the tracked headers. Applications must ship materials compiled for the bundled material version.
