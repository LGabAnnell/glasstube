# The engine

YouTube has no public API for what an account sees: its home feed, subscriptions, comments, likes. Apps
that show it use the same private endpoints youtube.com and the TV apps use. SmartTube, an Android TV
client, has a well-kept library for that (MediaServiceCore and SharedModules, MIT licensed). GlassTube runs
that library, unchanged, on a desktop Java VM, and talks to it over a pipe. When YouTube changes, updating
the library is usually all it takes.

## What is where

| Path | What |
|---|---|
| `engine/upstream/MediaServiceCore`, `engine/upstream/SharedModules` | SmartTube's code, as git submodules. Never edited here. |
| `engine/shim/` | Stand-ins for the parts of Android the library touches (`android.*`, `androidx.*`), and J2V8 on top of Javet (V8 for the JavaScript YouTube's player needs). |
| `engine/src/main/kotlin/Main.kt` | The bridge: reads requests, calls the library, writes answers. |
| `engine/src/main/kotlin/com/...` | Additions the library does not have (posting comments, subscriptions read in more ways), each in the library's own package. |
| `engine/build.sh`, `engine/run.sh` | Building with Gradle, and starting it with a suitable Java. |
| `src/youtube/Engine.{h,cpp}` | The application's side of the pipe. |

## The pipe

One JSON object per line, each way. A request:

```json
{"id": 12, "method": "comments", "params": {"videoId": "dQw4w9WgXcQ"}}
```

and its answer, with the same id: `{"id": 12, "result": {...}}` or `{"id": 12, "error": "..."}`. Requests
are answered in any order. `{"method": "cancel", "params": {"id": 12}}` drops one that is no longer
wanted. Lines with `"event"` instead of an id are things the engine says by itself: a sign-in code, a
chat message, a change of accounts.

`Main.kt` has one branch per method; `Engine::call` and `Engine::groups` are the two ways to use them from
C++ (`groups` for anything that returns lists of videos with a key for more).

## Starting, resting, failing

The app starts the engine when it is first needed and restarts it if it dies. The notification service
stops it after each look, so nothing stays in memory between looks. `engine/run.sh` looks for Java 17 or
newer in `JAVA_HOME`, SDKMAN and the path.

A missing stand-in shows as `engine: missing Android stand-in ...` on standard error: the library reached
for something of Android's that `engine/shim` does not have yet.

## Signing in

The engine signs in the way TV apps do: it shows a code, you enter it at google.com/device. The tokens
are kept in `~/.local/share/glasstube/engine`, readable by you only. GlassTube never sees the password.

## Updating SmartTube's code

```sh
cd engine/upstream/MediaServiceCore && git fetch && git checkout <new commit> && cd -
cd engine/upstream/SharedModules && git fetch && git checkout <new commit> && cd -
engine/build.sh
GLASSTUBE_NET=1 tests/run.sh engine_test
```

If the build fails, the library has started using another part of Android: add its stand-in to
`engine/shim`. Keep `Build.VERSION.SDK_INT` above 24 there: below that, the library turns off TLS
certificate checks for old devices.

## Packaging

`engine/build.sh` copies Google's `android.jar` into `engine/build/dist/lib` so the classes link. That
file comes with the Android SDK under Google's terms and must not be shipped in packages; a release
package needs it removed and the stand-ins completed instead.
