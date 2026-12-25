# DevOpsNX2

**Native DevOps diagnostic terminal for Nintendo Switch 2 homebrew** · v0.0.3 source preview

DevOpsNX2 is a C++17 and SDL2 application for an existing, working HBMenu environment. It uses libounce, not a browser or Linux. This release establishes the UI, local command dispatcher, network diagnostics and future cloud-provider boundaries. It is not a port of the official CLIs, a general shell, or an SSH client yet.

## Screenshots

These screenshots are desktop renders produced by the same C++ framebuffer renderer used on the console. They show fictional profile names and do not represent a physical Nintendo Switch 2 run or an authenticated cloud session.

| Terminal | Connection profiles |
| --- | --- |
| <img src="docs/screenshots/terminal.png" width="640" alt="Native terminal with a local profile context and planned service modules"> | <img src="docs/screenshots/profiles.png" width="640" alt="Profile list and selected OpenShift context"> |

<img src="docs/screenshots/profile-editor.png" width="900" alt="Editing a local profile name, service and environment">

## New in 0.0.3

- Graphical profile manager accessible by Minus or the `profiles` command.
- Create, edit, select and delete up to 16 local profiles.
- Choose SSH, AWS, Azure, OpenShift or Kubernetes and a Lab, Development, Test, Staging or Production environment.
- A selected profile is a local context label, not a connection. No addresses, accounts, credentials or cloud requests are supported yet.
- Profile storage validates names, rejects malformed or duplicate entries and preserves an invalid file rather than overwriting it.
- Shared framebuffer renderer and reproducible README screenshots.
- Profile storage and validation tests.

## Changes in 0.0.2

- Frame-driven curl multi HTTPS diagnostics, cancellable with B while the resolver is asynchronous.
- Live diagnostic phase in the terminal header and numeric curl error codes.
- `status` displays socket and ROMFS readiness, TLS backend, and asynchronous DNS capability.
- Explicit `tls sync` fallback for curl builds without asynchronous DNS; the UI may temporarily block during DNS.

## What works in the source preview

- SDL2 graphical terminal with a scrollback buffer, controller shortcuts and the Switch software keyboard.
- Socket initialization and local IPv4 diagnostic.
- An explicit HTTPS HEAD check against `https://example.com/`, with certificate and hostname validation, TLS 1.2 minimum, no redirects, no authentication, and configured connection/transfer timeouts.
- DNS, TCP and TLS elapsed timings when reported by curl; HTTP status and actionable transport errors.
- Separate provider registry for SSH, AWS, Azure, OpenShift and Kubernetes. All are labelled **planned**; no cloud requests are made.
- No command history or credentials written to storage; arbitrary command input is not echoed.

## Build for Nintendo Switch 2

Linux or WSL2, Docker, and a working local `ounce-devkit` image are required. The script checks libounce, installs missing devkitPro portlibs, embeds the Docker image's public CA bundle in ROMFS and builds the NRO. Refresh the image's certificate package through its supported update process if needed.

```bash
git clone https://github.com/amariscalc/DevOpsNX2.git
cd DevOpsNX2
bash switch2.sh 2>&1 | tee build-003.log
```

To use a different local image: `IMAGE=my-image:tag bash switch2.sh`.

Copy `dist/switch/DevOpsNX2/DevOpsNX2.nro` to `sdmc:/switch/DevOpsNX2/DevOpsNX2.nro`, then launch it from HBMenu. No configuration is necessary. A working HBMenu and network access are prerequisites; this app does not install or modify system software.

## Controls

| Input | Action |
| --- | --- |
| L / R | Cycle built-in commands |
| A | Run selected command |
| X | Open system software keyboard and submit a command |
| D-pad Up / Down | Scroll output |
| B | Cancel an active HTTPS check |
| Y | Clear terminal |
| − | Open profile manager |
| + | Exit normally |

## Commands

| Command | Behavior |
| --- | --- |
| `help` | Display supported commands |
| `version` | Display version |
| `net` | Display local IPv4 or an unavailable message |
| `tls` | Check DNS/TCP/verified HTTPS to the fixed public endpoint with async DNS |
| `tls sync` | Allow blocking DNS fallback explicitly |
| `status` | Display runtime and TLS backend capabilities |
| `providers` | List planned service modules |
| `profiles` | Open graphical local profile manager |
| `ssh help`, `aws help`, `az help`, `oc help`, `kubectl help` | Display module status and roadmap |
| `clear` | Clear the in-memory output |
| `exit` | Exit the app |

TLS requests are driven by curl multi from the render loop. The default `tls` command requires curl asynchronous DNS support. The explicit `tls sync` command allows a synchronous resolver and may block the UI until resolution returns; cancellation and timeout cannot be guaranteed during that blocking resolver call. The keyboard is disabled during an active check. The app deliberately refuses unknown commands and does not accept tokens, private keys or passwords. Never enter corporate secrets into this preview.

## Local profiles

Press Minus in the terminal:

| Input | Profile list | Editor |
| --- | --- | --- |
| Up / Down | Select profile | Select field |
| A | Activate local context | Edit name or cycle field |
| X | New profile | — |
| Y | Edit selected profile | Save |
| L / R | — | Cycle service or environment |
| ZR | Request deletion (A confirms) | — |
| B | Back/cancel deletion | Cancel edit |

The profile file is `sdmc:/switch/DevOpsNX2/profiles.tsv`. It stores only the name, service and environment. Profile selection lasts for the current session; stored profiles can be loaded on the next launch. Names are restricted to 32 ASCII letters, digits, spaces, underscores and hyphens. Do not use secrets or sensitive internal labels. A save is attempted via a temporary file and rename; filesystem behavior on Switch 2 still requires validation. A failed save does not commit the edit in memory. An invalid existing file is kept unchanged and the manager becomes read-only.

## Architecture

- `src/main.cpp`: controller, native keyboard, SDL2 renderer and bounded terminal output.
- `src/core.cpp`: exact-match command dispatcher, independent of platform and networking.
- `src/providers.cpp`: provider descriptions and extension points.
- `src/diagnostics.cpp`: local network and fixed HTTPS checks.
- `src/profiles.cpp`: local validated profile storage.
- `src/ui.cpp`: shared 1280 × 720 framebuffer drawing.
- `src/font.hpp`: embedded ASCII bitmap font; see `FONT-LICENSE.txt`.

## Roadmap

1. Validate rendering, keyboard, TLS trust and normal exit on physical Switch 2.
2. Validate asynchronous curl support and local profile persistence on hardware.
3. Evaluate SSH transport with verified host keys and authorized sessions.
4. Evaluate authenticated read-only OpenShift/Kubernetes, AWS and Azure integrations using official APIs and temporary credentials.

Future integrations must validate TLS, verify identities, follow least-privilege policies and avoid persistent plaintext credentials. Use only systems for which you have permission.

## Test status

```bash
bash tests/run.sh
```

The 16 host-side dispatcher checks, diagnostic lifecycle tests and profile validation/persistence checks pass. No tests send network requests. Recreate the three README screenshots with `bash tools/screenshots.sh` (C++17 compiler and Python Pillow required). The Switch 2 cross-build and hardware behavior are **not verified** here: this environment does not have Docker or ounce-devkit. In particular, verify SDL2 texture rendering, applet availability, TLS trust, profile persistence on microSD, and return to HBMenu on the console. The preview has no custom HBMenu icon.

## Credits

Created by [Alberto Antonio Mariscal Casado](https://github.com/amariscalc). Independent community project; not affiliated with Nintendo, AWS, Microsoft or Red Hat.

Development references: [libounce](https://github.com/ouncebrew/libounce), [ounce-devkit](https://github.com/ouncebrew/ounce-devkit), [HomeNX2](https://github.com/amariscalc/HomeNX2), SDL2, libcurl, Mbed TLS and DejaVu Sans Mono. The raster font license is included separately.
