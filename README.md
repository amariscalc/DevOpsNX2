# DevOpsNX2

**Native DevOps diagnostic terminal for Nintendo Switch 2 homebrew** · v0.0.1 source preview

DevOpsNX2 is a C++17 and SDL2 application for an existing, working HBMenu environment. It uses libounce, not a browser or Linux. This release establishes the UI, local command dispatcher, network diagnostics and future cloud-provider boundaries. It is not a port of the official CLIs, a general shell, or an SSH client yet.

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
bash switch2.sh 2>&1 | tee build-001.log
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
| Y | Clear terminal |
| + | Exit normally |

## Commands

| Command | Behavior |
| --- | --- |
| `help` | Display supported commands |
| `version` | Display version |
| `net` | Display local IPv4 or an unavailable message |
| `tls` | Check DNS/TCP/verified HTTPS to the fixed public endpoint |
| `providers` | List planned service modules |
| `ssh help`, `aws help`, `az help`, `oc help`, `kubectl help` | Display module status and roadmap |
| `clear` | Clear the in-memory output |
| `exit` | Exit the app |

A diagnostic TLS request runs synchronously; the display shows its busy state and returns after the request finishes. Some resolver backends may not honor the configured timeout during DNS. The app deliberately refuses unknown commands and does not accept connection profiles, tokens, private keys or passwords. Never enter corporate secrets into this preview.

## Architecture

- `src/main.cpp`: controller, native keyboard, SDL2 renderer and bounded terminal output.
- `src/core.cpp`: exact-match command dispatcher, independent of platform and networking.
- `src/providers.cpp`: provider descriptions and extension points.
- `src/diagnostics.cpp`: local network and fixed HTTPS checks.
- `src/font.hpp`: embedded ASCII bitmap font; see `FONT-LICENSE.txt`.

## Roadmap

1. Validate rendering, keyboard, TLS trust and normal exit on physical Switch 2.
2. Add a non-blocking network layer and explicit connection profiles.
3. Evaluate SSH transport with verified host keys and authorized sessions.
4. Evaluate authenticated read-only OpenShift/Kubernetes, AWS and Azure integrations using official APIs and temporary credentials.

Future integrations must validate TLS, verify identities, follow least-privilege policies and avoid persistent plaintext credentials. Use only systems for which you have permission.

## Test status

```bash
bash tests/run.sh
```

The 13 host-side dispatcher checks pass. The host compiler also syntax-checked the portable curl diagnostics. The Switch 2 cross-build and hardware behavior are **not verified** here: this environment does not have Docker or ounce-devkit. In particular, verify SDL2 rendering, applet availability, TLS trust, and return to HBMenu on the console. The preview has no custom HBMenu icon.

## Credits

Created by [Alberto Antonio Mariscal Casado](https://github.com/amariscalc). Independent community project; not affiliated with Nintendo, AWS, Microsoft or Red Hat.

Development references: [libounce](https://github.com/ouncebrew/libounce), [ounce-devkit](https://github.com/ouncebrew/ounce-devkit), [HomeNX2](https://github.com/amariscalc/HomeNX2), SDL2, libcurl, Mbed TLS and DejaVu Sans Mono. The raster font license is included separately.
