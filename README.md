# DevOpsNX2

**Native DevOps workspace for Nintendo Switch 2 homebrew.** Created by [@amariscalc](https://github.com/amariscalc).

DevOpsNX2 is a C++17 and SDL2 application built with libounce for an existing, working HBMenu environment. It brings a terminal, connection profiles, custom environments, network diagnostics, OpenShift/Kubernetes browsing, GitHub, GitHub Actions and offline cloud inventories together in a controller-friendly workspace. It is an independent homebrew source preview, not a port of the official cloud CLIs or a general-purpose shell.

<img src="docs/screenshots/dashboard.png" width="1000" alt="DevOpsNX2 workspace dashboard">

[Build](#build-for-nintendo-switch-2) · [Cluster workspace](#openshift-and-kubernetes) · [Authentication](#authentication) · [GitHub](#github-and-github-actions) · [Controls](#controls) · [Testing](#testing)

## Capabilities

| Module | Current capability |
| --- | --- |
| OpenShift / Kubernetes | Authenticated project/namespace and resource metadata browsing, named server-generated details, explicit pagination, offline snapshots and permission reviews |
| Authentication | Cluster access token, supported OpenShift username/password challenge, configured OAuth/OIDC device flow |
| Connections | Local provider profiles, Certification/Development, Preproduction, Production and custom categories |
| GitHub | Public and authorized private repository metadata, optional fine-grained token |
| GitHub Actions | Recent workflow runs, jobs and steps, status and elapsed time (read-only) |
| Terminal / diagnostics | Native software keyboard, command palette, local IPv4, verified HTTPS checks and timings |
| SSH | Manual authorized lab server identity check, optional libssh2 |
| AWS / Azure | Profile-bound offline inventory, resource filters, CLI reference, HTTPS preflight and scoped live Azure ARM resource metadata with Entra sign-in |
| Chromium NX2 | Planned browser integration |

All screenshots are desktop renders created using the native C++ framebuffer renderer. They display fictional data, not a physical console run or real authenticated cloud response. Additional examples are in [docs/screenshots](docs/screenshots).

## Workspace

| Terminal and palette | Connection profiles |
| --- | --- |
| <img src="docs/screenshots/terminal.png" width="640" alt="Native terminal with profile context"> | <img src="docs/screenshots/profiles.png" width="640" alt="Connection profile list"> |
| <img src="docs/screenshots/command-palette.png" width="640" alt="Command palette"> | <img src="docs/screenshots/environments.png" width="640" alt="Environment category manager"> |

Profiles store names, provider, environment, optional hostname and port, and optional non-secret cloud setup (AWS region or Azure tenant/client IDs), never credentials. The three default categories are persistent; custom categories can be added, renamed, colored and marked critical. Production remains critical. Categories organize profiles and do not assign permissions on the remote system.

## OpenShift and Kubernetes

Use a saved authorized OpenShift or Kubernetes profile. Set its trusted API hostname and port (for example 6443 when appropriate) and activate it in Connections. Open Clusters from the sidebar, Y on the dashboard or the `cluster` command.

### Live resource browser

1. A opens Permissions; Y opens Sign in.
2. After loading a session, return to Permissions, then press Right to open Live.
3. Left switches between the project/namespace directory and resource view. A explicitly requests the selected list. In the directory use Up/Down and Right to select a project. If directory listing is forbidden or unsupported, switch to resources and enter a known authorized namespace with X.
4. ZL filters the current page by name (case-insensitive substring); press ZL again to clear. The filter remains active across refresh and next-page requests, and clears when changing projects or resource types.
5. L/R selects Pods, Deployments, Services, Routes, PersistentVolumeClaims, ConfigMaps or Secrets. A refreshes the first page; Y requests the next page when available. Up/Down selects and scrolls the current page; Right opens the selected named resource detail. ZR accepts a known resource name for a direct named GET without requiring list access. B cancels an active local request or returns.

<img src="docs/screenshots/cluster-live-projects.png" width="1000" alt="Illustrative project directory">

| Resource page | Permission denial |
| --- | --- |
| <img src="docs/screenshots/cluster-live-resources.png" width="640" alt="Illustrative authenticated names-only resource page"> | <img src="docs/screenshots/cluster-live-denied.png" width="640" alt="Illustrative HTTP 403 response"> |

| Name filter | No matching names |
| --- | --- |
| <img src="docs/screenshots/cluster-live-filter.png" width="640" alt="Illustrative local name filter"> | <img src="docs/screenshots/cluster-live-filter-empty.png" width="640" alt="Filter returned no matching names in the current page"> |

The browser displays the request status, current page count and resource type separately. The filter only searches names already present in the current page; it does not search the whole cluster and never changes authorization or pagination. A filtered-empty page is not an empty cluster or a permission denial.

The connected user's actual API authorization determines whether each list is returned. The client does not infer a role from environment categories or from an empty list. Requests are explicit, read-only, scoped to a selected namespace for resources, and paginated with a 50-name page limit and a 256 KiB response bound. The directory uses the OpenShift projects API or Kubernetes namespaces API as appropriate. Only [PartialObjectMetadataList](https://kubernetes.io/docs/reference/using-api/api-concepts/#metadata-only-fetches) responses are accepted; no full-resource fallback is attempted. API support varies, particularly on aggregated APIs. A 403 is distinguished from 401, unsupported responses (404/405/406), expired pagination (410), and invalid/failed transport. No secret values, labels, annotations or resource bodies are displayed or written to disk. The list view is names-only. Named detail requests are separate, explicitly initiated GETs. No resource logs or mutations are supported.

### Live resource detail

Right opens the selected resource; ZR lets you enter a known resource name (useful when the user has named GET permission but not list permission). A refreshes, Up/Down scrolls and B returns to the cached list. The request asks the [Kubernetes Table API](https://kubernetes.io/docs/reference/using-api/api-concepts/#table-fetches) for a single named object with `includeObject=None`. It accepts a matching Table representation only, with no embedded object or full-object fallback.

| Pod details | Deployment details |
| --- | --- |
| <img src="docs/screenshots/cluster-live-pod-detail.png" width="640" alt="Illustrative Pod readiness and restart count"> | <img src="docs/screenshots/cluster-live-deployment-detail.png" width="640" alt="Illustrative Deployment replica information"> |
| <img src="docs/screenshots/cluster-live-pvc-detail.png" width="640" alt="Illustrative PVC capacity and storage class"> | <img src="docs/screenshots/cluster-live-detail-denied.png" width="640" alt="Illustrative named GET permission denial"> |

The detail view highlights up to three server-reported summary fields alongside the scrollable field list; it does not infer a health score. The server supplies the available columns: Pods readiness/status/restarts, Deployments ready/up-to-date/available, Services type/IPs/ports, Routes host/service/termination, PVC phase/capacity/class, and ConfigMaps/Secrets key counts (Secret type where supplied). Only recognized operational scalar fields are displayed; Secret values and full YAML/JSON manifests are not requested or shown. Fields are not guaranteed on every API implementation; aggregated endpoints can reject Table negotiation. A named GET is authorized independently of list; a 403 does not imply the resource is missing.

### Authentication

| Token | Username / Password | SSO / OIDC |
| --- | --- | --- |
| <img src="docs/screenshots/cluster-login-token.png" width="400" alt="Token method"> | <img src="docs/screenshots/cluster-login-password.png" width="400" alt="Password method with illustrative challenge"> | <img src="docs/screenshots/cluster-login-sso.png" width="400" alt="Fictional device sign-in code"> |

In Permissions press Y. L/R selects the method; A starts the selected method, X removes the token, B returns or cancels an active request.

- **Access token:** masked keyboard, up to 1024 characters manually; the session supports automatically obtained tokens up to 4096 characters.
- **Username/password:** enter the exact trusted OpenShift OAuth HTTPS origin and username. The documented [challenge/implicit token response](https://docs.redhat.com/en/documentation/openshift_container_platform/4.21/html/authentication_and_authorization/configuring-internal-oauth) is supported only when a Basic challenge is available at that origin. Password is requested after that challenge; no redirect is followed or password forwarded. PKCE-only and interactive flows are not supported by this method.
- **SSO/OIDC:** configure administrator-approved device authorization and token endpoints on one HTTPS origin, registered public client ID and scope. Complete sign-in on another trusted device using the verification site and your own displayed code. A checks completion, respecting provider timing and expiry. ZL selects OIDC ID token (default) or access token, according to what the cluster has been configured to accept. This [device authorization grant](https://www.rfc-editor.org/rfc/rfc8628) is not universal OpenShift SSO; it requires provider and cluster support, and does not implement browser OAuth/PKCE. Query-bearing verification URLs and cross-origin device/token endpoints are not supported.

The current session and identity configuration are RAM-only. TLS verification, bundled public CA, no redirects/proxy/netrc, bounded responses and asynchronous DNS are required. No password is persisted or printed. App-owned buffers are wiped on a best-effort basis; the OS/TLS library can retain internal copies. Sign-in success does not prove cluster authorization. Exit from Permissions, changing profile or removing the token clears the local session; this is not remote token revocation. Private CA import, discovery, embedded browser and automatic refresh remain unimplemented.

### Permissions

<img src="docs/screenshots/cluster-review.png" width="1000" alt="Profile-bound permission review">

X sets the namespace; L/R selects a resource; ZL/ZR selects list, get, create, update or delete. A explicitly submits a [SelfSubjectAccessReview](https://kubernetes.io/docs/reference/kubernetes-api/definitions/self-subject-access-review-v1-authorization/) for the current identity. The review does not execute the selected verb. Allowed/Not allowed, authentication rejection, forbidden review request, unavailable API and malformed responses remain distinct. A namespace-wide resource review is advisory: named objects, subresources, selectors and admission policies can differ.

### Offline resource snapshots

| Pods | Routes |
| --- | --- |
| <img src="docs/screenshots/cluster-pods.png" width="640" alt="Offline pod summary"> | <img src="docs/screenshots/cluster-routes.png" width="640" alt="Offline routes summary"> |
| <img src="docs/screenshots/cluster-deployments.png" width="640" alt="Offline deployment summary"> | <img src="docs/screenshots/cluster-services.png" width="640" alt="Offline service summary"> |
| <img src="docs/screenshots/cluster-pvcs.png" width="640" alt="Offline PVC summary"> | <img src="docs/screenshots/cluster-configmaps.png" width="640" alt="Offline ConfigMap summary"> |
| <img src="docs/screenshots/cluster-secrets.png" width="640" alt="Offline Secret metadata without values"> | <img src="docs/screenshots/cluster-access-denied.png" width="640" alt="Recorded access denied"> |

The separate offline explorer shows fictional demo data or a reviewed summary file: pod phase and ready containers, deployment replicas, service type and port count, route admission/host/target/TLS, PVC volume information, ConfigMap key count and Secret type/immutability. Recorded access states are not live authorization checks. An empty listed resource set is different from denied, unavailable or unknown access. Never copy raw Secret manifests or sensitive ConfigMaps to the SD card.

Convert an already authorized, reviewed JSON export for one namespace on a trusted workstation:

```bash
python3 tools/cluster_snapshot.py --namespace demo-dev --input approved-resources.json --output cluster.tsv
```

The converter does not contact a server or read kubeconfig. It rejects Secret inputs containing data/stringData and produces no values. Review the output and copy `cluster.tsv` to `sdmc:/switch/DevOpsNX2/`. X loads the file; Y restores the demo; ZL/ZR switches namespace, L/R cycles kind, Up/Down navigates. See [the snapshot converter](tools/cluster_snapshot.py) for the TSV schema and the parser for validation. Both V1 and V2 formats are readable; bounded to 64 KiB, 32 namespaces and 256 resource rows.

## GitHub and GitHub Actions

| Repository | Workflow runs |
| --- | --- |
| <img src="docs/screenshots/github-result.png" width="640" alt="Example repository metadata"> | <img src="docs/screenshots/actions-result.png" width="640" alt="Example workflow run result"> |

| Needs-review run filter | Job and step progress |
| --- | --- |
| <img src="docs/screenshots/actions-filter.png" width="640" alt="Illustrative needs-review filter"> | <img src="docs/screenshots/jobs-progress.png" width="640" alt="Illustrative in-progress job and step counts"> |

<img src="docs/screenshots/jobs-result.png" width="1000" alt="Illustrative workflow job and step detail">

Open GitHub (dashboard X or `github`). X selects an exact owner/repository, A explicitly fetches metadata, Y switches to Actions. Public access is default; ZL enters/removes a short-lived repository-scoped [fine-grained token](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/managing-your-personal-access-tokens) with read-only Metadata and Actions permissions when the user has authorized private access. The fixed HTTPS GitHub API host is used with no redirects or stored credentials. Editing target or leaving the view removes the token and cached data.

The Actions view displays up to five recent runs (first page), selected run status, UTC timing and estimated duration. L/R cycles local filters (All, Success, Active, Needs review, Other), with counts covering only the loaded page. Needs review includes failed, timed-out, action-required, startup-failure and stale completed runs; other or unknown statuses remain visible in Other/All. Up/Down selects a visible run; ZR requests jobs for that exact run (first five jobs, latest attempt). In jobs, L/R cycles jobs and Up/Down selects steps; the progress bar shows server-reported counts of completed steps, including failed and skipped steps, not estimated time or workflow-wide completion. A refreshes, B cancels or returns. No logs, artifacts, dispatch, reruns, remote cancellation or writes are implemented. Timing is illustrative, not billable duration.

## AWS and Azure inventory

| AWS | Azure |
| --- | --- |
| <img src="docs/screenshots/cloud-aws.png" width="640" alt="Fictional AWS inventory"> | <img src="docs/screenshots/cloud-azure.png" width="640" alt="Fictional Azure inventory"> |

<img src="docs/screenshots/cloud-local.png" width="1000" alt="Illustrative profile-bound local inventory">

Open Cloud from the dashboard, sidebar or the `cloud` command. Left/Right changes provider (resets to fictional demo); L/R changes resource kind and Up/Down selects a resource. Y restores the fictional demo. To load your own approved offline inventory, first activate an AWS or Azure connection in Connections, then open the matching provider and press X.

Press **ZL** to find a resource by part of its name or location. Matching ignores ASCII case. **ZR** cycles through reported states, starting with Failed. Both filters work together with the selected resource kind. The counter shows matches across the entire loaded inventory, with four rows per page. Press **B** to clear active filters, then **B** again to leave. Loading a new inventory resets the filters. Searches stay in memory and make no network requests.

<img src="docs/screenshots/cloud-filtered.png" width="1000" alt="Azure demo filtered to failed resources in locations containing west">

Press **Minus (−)** on a matching row to read its full name, location, reported state and inventory source. Use **Up/Down** to browse the filtered results or **L/R** to jump to the first resource on the previous or next page. **B** returns to the list with your filters and current selection intact. Demo details always identify their sample origin, even when a profile is active.

<img src="docs/screenshots/cloud-detail.png" width="1000" alt="Offline AWS resource details with a long EKS cluster name and profile source">

Copy a reviewed tab-separated file to `sdmc:/switch/DevOpsNX2/aws.tsv` or `sdmc:/switch/DevOpsNX2/azure.tsv`. The first line is `DEVOPSNX2_CLOUD_V1<TAB>provider<TAB>exact profile name`. Each subsequent row is `kind<TAB>name<TAB>location<TAB>state` (literal tabs, no header). Example files: [AWS](docs/examples/aws.tsv), [Azure](docs/examples/azure.tsv). Adapt the profile label to your active connection.

- AWS kinds: EC2, EKS, RDS, S3, Lambda.
- Azure kinds: VM, AKS, Storage, AppService, SQL.
- Common snapshot states: Available, Running, Stopped, Pending, Failed, Unknown. These are manually normalized snapshot labels, not inferred cloud health.
- Names and locations accept ASCII letters, numbers, dots, underscores and hyphens; up to 256 rows and 64 KiB. Duplicate rows, unknown kinds, invalid states, unexpected columns and provider/profile mismatches are rejected.

Only include inventory metadata you are authorized to keep on microSD. Do not copy credentials, tokens, private keys, connection strings or raw API responses. The parser does not verify the provenance or freshness of an offline file; a matching profile label is a local organization check, not an authorization check. The inventory view itself makes no network requests and cannot establish AWS/Azure identity, discover resources, or modify cloud infrastructure.

### Build an offline inventory from reviewed JSON

The [cloud inventory converter](tools/cloud_inventory.py) creates the same V1 TSV used by the app. It consumes already authorized **projected JSON arrays** from a trusted workstation, not raw CLI responses. Export or review only the three fields below for each resource; supply its location explicitly if the original command does not report it.

```json
[
  {"name": "demo-api", "location": "eu-west-1", "state": "running"},
  {"name": "demo-batch", "location": "eu-west-1"}
]
```

Set the exact active profile name and combine multiple kinds or locations with repeated `--source KIND=FILE` arguments:

```bash
python3 tools/cloud_inventory.py --provider AWS --profile "Demo AWS" \
  --source EC2=docs/examples/aws-ec2.json --output aws.tsv

python3 tools/cloud_inventory.py --provider Azure --profile "Demo Azure" \
  --source VM=docs/examples/azure-vm.json --output azure.tsv
```

The example inputs are fictional. All five resource kinds per provider are accepted; each input must be an array of objects containing only `name`, `location` and optional `state`. Common normalized states are case-insensitive; a few explicit provider aliases (such as EKS `ACTIVE` and Azure VM `PowerState/deallocated`) are mapped to snapshot labels. Missing or unrecognized well-formed states become `Unknown`; provisioning success is not a health assessment. Invalid fields, duplicate JSON keys or resource rows, mismatched kinds, and oversized inputs fail the entire conversion.

The tool performs no discovery, authentication, CLI execution or network requests. It does not read cloud configuration, and it rejects extra fields rather than copying raw responses. Review the projected names/locations and the finished TSV before transferring it. Limits: 32 source files, 8 MiB combined JSON input, 256 resource rows, 64 KiB output. By default an existing output is preserved; pass `--replace` for an explicit atomic update after validation. Run the converter on a local workstation filesystem supporting hard links and atomic rename, then copy the reviewed TSV to microSD.

### Cloud connection preflight

| AWS setup | Azure setup |
| --- | --- |
| <img src="docs/screenshots/cloud-aws-connection.png" width="640" alt="AWS Identity Center region selection and preflight"> | <img src="docs/screenshots/cloud-azure-connection.png" width="640" alt="Azure tenant and client ID fields"> |

<img src="docs/screenshots/cloud-preflight-result.png" width="1000" alt="Illustrative HTTPS transport response with no sign-in">

Activate a matching cloud profile and press A in Cloud. For AWS, X sets a supported public-partition IAM Identity Center region. For Azure, X sets the tenant GUID and Y sets an approved application client GUID; these are optional for the public transport check and checked only for syntax. ZR explicitly saves the non-secret setup to the selected profile; ZL clears the editable setup (ZR saves that change). Leaving the screen discards unsaved edits. Setup is restored when reopening the profile. The profile format is V3; V1/V2 files are read with empty cloud setup fields and migrated when saved. No passwords, keys, tokens or client secrets are accepted. Tenant/client IDs are not credentials but can be sensitive metadata in some organizations, so save only with permission.

L/R chooses the identity or control endpoint, A explicitly sends an unauthenticated HTTPS HEAD, and B cancels or returns. The endpoints are generated from the supported AWS region list ([Identity Center](https://docs.aws.amazon.com/general/latest/gr/sso.html), [STS](https://docs.aws.amazon.com/general/latest/gr/sts.html)) or fixed public Azure ([Microsoft Entra](https://learn.microsoft.com/en-us/entra/identity-platform/v2-oauth2-device-code), [Azure Resource Manager](https://learn.microsoft.com/en-us/cli/azure/azure-cli-endpoints)). There is no custom URL, proxy, redirect following, credential exchange, account discovery or resource operation. The same CA verification, async DNS and timeouts as the diagnostics module apply.

Each endpoint keeps its own result for the current screen; editing setup or leaving the screen clears both. No automatic checks are scheduled. An HTTP response, including a 401/403/404 or redirect, can show successful HTTPS transport but not successful authentication, tenant validation, API capability or permissions. The UI always labels the session Not signed in. AWS Identity Center client registration remains future work; Azure offers the separate Entra sign-in and scoped resource reader below.

### Azure Entra sign-in and live resource inventory

| Start check | Fictional device code |
| --- | --- |
| <img src="docs/screenshots/cloud-azure-signin.png" width="640" alt="Azure identity check with fictional approved client IDs"> | <img src="docs/screenshots/cloud-azure-device.png" width="640" alt="Illustrative Azure device verification code"> |

<img src="docs/screenshots/cloud-azure-verified.png" width="1000" alt="Fictional Azure resource group inventory after sign-in">

This is a read-only, temporary session for an approved Microsoft Entra public-client registration. It is not a persistent Azure credential cache. Select an authorized Azure profile, enter its tenant and client GUIDs, and press Minus in the Cloud connection screen. Press A to start. The public-cloud tenant-specific HTTPS endpoints are constructed internally; custom authorities, tenant aliases, redirects, client secrets, passwords and refresh-token caching are not supported. The app requests only the delegated Azure Resource Manager user permission.

On your own trusted device, complete your own sign-in using the Microsoft device verification page and the code displayed by the console. Never accept or share somebody else's code. A explicitly checks completion after the provider's polling interval; no polling occurs automatically. B cancels and clears the local request. Only the documented public Microsoft verification-page URLs are accepted. Provider error, denial, code expiry, invalid response or TLS failure stops or defers the check.

A successful response is recognized only from the fixed verified token endpoint and a bounded Bearer-shaped token response with a valid expiry. The access token stays in RAM for at most ten minutes or the provider's shorter expiry (with a five-second margin). There is no refresh, export, disk cache or token display. The app clears its session and resource rows on sign-out, expiry, authentication failure, navigation away or exit; buffer cleanup is best effort. Sign-in itself does not establish access to a resource group.

After sign-in, X enters an explicitly authorized subscription GUID and Y enters the resource group name. A requests the selected group's resource metadata using Microsoft's [Resources – List By Resource Group API](https://learn.microsoft.com/en-us/rest/api/resources/resources/list-by-resource-group?view=rest-resources-2021-04-01). Azure evaluates RBAC for the signed-in identity. There is no automatic subscription or group discovery, account-wide scan, role bypass, write operation, secret-value request or state-changing action. Only names, types and locations are displayed, including VM, AKS, Storage and App Service resources when returned by ARM. B cancels and signs out. Up/Down browses the returned rows. HTTP 403 is shown as denied, 401 ends the session, and no retry is automatic. The reader requests at most 50 rows in the first page with a 128 KiB response bound, ignores unrelated fields, and marks a nonempty continuation as incomplete without following its URL. Empty results are not a proof of broad lack of access. Resource status and provider-specific details are not requested. Use a disposable authorized test tenant and approved client registration; tenant security policy may prohibit device flow. Tokens exceeding the parser's 4096-byte bound are rejected. See [Microsoft's device authorization grant](https://learn.microsoft.com/en-us/entra/identity-platform/v2-oauth2-device-code) for provider prerequisites.

## Diagnostics and SSH

| Verified HTTPS example | SSH identity check |
| --- | --- |
| <img src="docs/screenshots/diagnostics-success.png" width="640" alt="Illustrative verified HTTPS timing"> | <img src="docs/screenshots/ssh-verified.png" width="640" alt="Illustrative verified SSH host key"> |

The HTTPS diagnostic checks the fixed public endpoint with verified TLS and reports DNS/TCP/TLS/HTTP observations. SSH is an explicit lab host identity verification only, not a remote terminal.

## Build for Nintendo Switch 2

Linux or WSL2, Docker, and a working local `ounce-devkit` image are required. The script checks libounce, installs missing devkitPro portlibs, embeds the Docker image's public CA bundle in ROMFS and builds the NRO. Refresh the image's certificate package through its supported update process if needed.

```bash
git clone https://github.com/amariscalc/DevOpsNX2.git
cd DevOpsNX2
bash switch2.sh 2>&1 | tee build.log
```

The script installs `switch-libssh2` when needed. If the optional portlib is incompatible with your SDK, build without SSH using `ENABLE_SSH=0 bash switch2.sh`. Other features remain available.

To use a different local image: `IMAGE=my-image:tag bash switch2.sh`.

The script checks the NRO icon, metadata and ROMFS presence before copying the binary to the distribution directory. If this check fails, see the build log; the previously distributed file (if present) is not updated.

Copy `dist/switch/DevOpsNX2/DevOpsNX2.nro` to `sdmc:/switch/DevOpsNX2/DevOpsNX2.nro`, then launch it from HBMenu. No configuration is necessary. A working HBMenu and network access are prerequisites; this app does not install or modify system software.

## Controls

### Overview dashboard

| Input | Action |
| --- | --- |
| D-pad | Move between eight workspace tool cards |
| A | Open selected tool |
| X | Open GitHub repository browser |
| Tap card (experimental) | Open that tool |
| + | Exit normally |

The overview displays current initialization and local profile metadata only. An explicit terminal diagnostic or SSH identity check is required to test the corresponding transport.

### Network diagnostics

| Input | Action |
| --- | --- |
| A | Start the fixed, verified HTTPS check |
| Y | Refresh local IPv4 information |
| B | Cancel active check, otherwise return |
| + | Exit normally |

The last observation is shared with the terminal in memory. Graphical HTTPS checks are asynchronous only; use the explicit terminal fallback only if you accept synchronous DNS blocking.

### Terminal

| Input | Action |
| --- | --- |
| L / R | Cycle built-in commands |
| A | Run selected command |
| X | Open system keyboard; run exact command or show matching suggestions |
| D-pad Left / Right | Open recent commands / command palette |
| D-pad Up / Down | Scroll output |
| B | Cancel an active HTTPS check, otherwise return to Overview |
| Y | Clear terminal |
| − | Open profile manager |
| ZL | Open offline command catalog |
| ZR | Open SSH identity check |
| Tap sidebar (experimental) | Switch views when no diagnostic or profile edit is active |
| + | Exit normally |

### Command palette

| Input | Action |
| --- | --- |
| L / R | Cycle provider or Recent group |
| Up / Down | Select a command |
| X | Search a command prefix |
| A | Use selected canonical command |
| Y | Clear recent history (Recent group only) |
| B | Return to terminal |
| + | Exit normally |

The palette does not store raw search text. The 12-entry history exists only in memory until exit; clearing terminal output does not clear it. To remove the recent list, open Recent and press Y. Never type secrets into the keyboard.

## Commands

| Command | Behavior |
| --- | --- |
| `help` | Display supported commands |
| `version` | Display version |
| `net` | Display local IPv4 or an unavailable message |
| `diagnostics` | Open graphical network diagnostics |
| `tls` | Check DNS/TCP/verified HTTPS to the fixed public endpoint with async DNS |
| `tls sync` | Allow blocking DNS fallback explicitly |
| `status` | Display runtime and TLS backend capabilities |
| `providers` | List service modules |
| `catalog` | Open graphical offline CLI reference catalog |
| `github` | Open GitHub repository browser |
| `actions` | Open GitHub Actions run monitor |
| `cluster` | Open cluster explorer, permission review and authenticated browser |
| `cloud` | Open offline AWS/Azure inventory |
| `profiles` | Open graphical local profile manager |
| `ssh check` | Open manual SSH lab identity check |
| `ssh status` | Show libssh2 build/runtime status |
| `ssh help`, `aws help`, `az help`, `oc help`, `kubectl help` | Display module status and roadmap |
| `clear` | Clear the in-memory output |
| `exit` | Exit the app |

TLS requests are driven by curl multi from the render loop. The default `tls` command requires curl asynchronous DNS support. The explicit `tls sync` command allows a synchronous resolver and may block the UI until resolution returns; cancellation and timeout cannot be guaranteed during that blocking resolver call. The keyboard is disabled during an active check. The terminal deliberately refuses unknown commands and does not accept tokens, private keys or passwords. GitHub fine-grained tokens are entered only through the dedicated password keyboard described above. Never enter production or corporate secrets into an unverified preview.

## Cloud command catalog

The reference includes `aws --version`, `aws sts get-caller-identity`, `az version`, `az account show`, `oc version --client`, `oc whoami`, `oc project -q`, `kubectl version --client` and `kubectl config current-context`. All are references for the official desktop CLIs. The samples are fictional, and the same exact strings in DevOpsNX2 show help rather than executing anything.

- L/R cycles providers.
- Up/Down selects a reference.
- A shows the reference in the terminal.
- B returns without selecting.

Documentation: [AWS CLI reference](https://docs.aws.amazon.com/cli/latest/reference/), [Microsoft Azure CLI reference](https://learn.microsoft.com/cli/azure/reference-index), [OpenShift CLI documentation](https://docs.redhat.com/en/documentation/openshift_container_platform/), [kubectl reference](https://kubernetes.io/docs/reference/kubectl/).

## SSH lab identity check

For an authorized lab server only, obtain its actual host-key SHA256 fingerprint from a trusted administrator or server console before opening the app. Do not copy an unknown fingerprint from the network and accept it automatically. The key algorithm must match the negotiated host key.

1. Select `ssh status` to check the library is included.
2. Select `ssh check` and enter a private LAN IPv4 address and the independently trusted fingerprint.
3. Move to Verify identity and press A. B cancels or returns to the originating view.
4. The app closes the transport after the check. A mismatch or missing hash fails closed. It never prompts for a password, sends a key or opens a remote session.

Only RFC1918 IPv4 addresses and port 22 are supported in this preview; no port ranges, scanning, discovered trust, stored endpoints, stored pins or remote commands. The inputs remain in memory until leaving the screen. The isolated desktop OpenSSH fixture now validates the match/mismatch/cancel/timeout paths; interoperability with the devkitPro port and physical Switch 2 is still pending.

## Local profiles

Open the Connection profiles card on the dashboard or press Minus in the terminal:

| Input | Profile list | Editor |
| --- | --- | --- |
| Up / Down | Select profile | Select field |
| A | Activate local context | Edit name, host, port or cycle selection |
| X | New profile | — |
| Y | Edit selected profile | Save |
| L / R | Filter by service | Cycle service or environment |
| Left / Right | Filter by environment | — |
| ZL | Open environment manager | — |
| ZR | Request deletion (A confirms) | — |
| B | Back/cancel deletion | Cancel edit |
| Tap filter or row (experimental) | Cycle filter or select row; A activates | Disabled |

### Environment manager

Press ZL in the connection profile list. Up/Down selects a category; X creates, Y renames, L/R cycles color, A toggles critical status, ZR requests deletion of an unused custom category, B returns. Production remains critical. Reassign profiles in the profile editor before deleting their category.

The profile file is `sdmc:/switch/DevOpsNX2/profiles.tsv` (format 3). It stores categories and local profile names, service, category ID, optional host and port, and optional non-secret cloud setup. Active profile and filters are session-only. The profile manager does not accept credentials. Host metadata must not contain secrets or URLs. Profile labels remain 32 ASCII letters/digits/spaces/underscores/hyphens; category names are up to 48 UTF-8 bytes with Latin-1 letters supported. The first successful explicit save upgrades legacy format 1 or 2 files. A temporary file and rename are used; failed saves leave the active in-memory store unchanged, and an invalid existing file is kept read-only. Physical microSD behavior needs validation.


## Architecture

| Layer | Responsibility |
| --- | --- |
| `src/main.cpp`, `src/ui.cpp` | Native app loop, input, software keyboard, 1280 × 720 renderer |
| `src/core.cpp`, `src/command_palette.cpp`, `src/catalog.cpp` | Allowlisted local commands and offline references |
| `src/profiles.cpp` | Profile storage, categories, validation and filters |
| `src/diagnostics.cpp`, `src/ssh_probe.cpp` | HTTPS diagnostic and manually scoped SSH identity check |
| `src/cluster_login.cpp`, `src/cluster_review.cpp` | Endpoint-bound sessions, verified TLS authentication, Azure temporary read sessions, permission review and metadata transport |
| `src/cluster_live.cpp`, `src/cluster_detail.cpp`, `src/cluster_access.cpp`, `src/cluster_snapshot.cpp` | Live metadata pagination, bounded named Table detail, permission decisions and offline summary model |
| `src/github_lookup.cpp`, `src/github_session.cpp`, `src/github_state.cpp` | Repository-scoped read-only API client and view models |
| `src/cloud_connection.cpp` | Cloud configuration, fixed HTTPS preflight targets, Azure endpoint scope and bounded metadata parsing |
| `src/cloud_inventory.cpp` | Bounded local cloud inventory parsing, provider/kind filters and profile-label matching |
| `src/providers.cpp`, `src/integrations.hpp` | Provider integrations and extension registry |
| `tools/` | Screenshot renderer, offline cluster/cloud exporters, fonts, icon and NRO validation |

## Testing

```bash
bash tests/run.sh
bash tools/screenshots.sh
python3 tools/check_nro.py dist/switch/DevOpsNX2/DevOpsNX2.nro
```

Host-side tests cover dispatcher, palette, profile/category persistence, diagnostics, SSH fingerprint checks, GitHub response/session handling, run filters and completed-step counts, cluster login, Azure fixed endpoint, verification-page, token lifetime and resource metadata validation, permissions, strict partial metadata lists, named Table detail validation, pagination query handling, local name filtering and offline snapshot validation, including AWS/Azure inventory limits, projected JSON conversion and native parser interoperability, profile matching, endpoint construction, independent preflight results, cancellation and V1/V2 profile migration. The screenshot tool requires a C++17 compiler and Python Pillow. Synthetic NRO checks validate packaging metadata, not execution correctness.

Optional isolated OpenSSH handshake test (OpenSSH server, ssh-keygen, Python 3 and host libssh2 required):

```bash
bash tests/ssh_integration.sh
```

The test uses temporary files and an ephemeral loopback listening socket; it does not authenticate or run remote commands. No real credentials or external authenticated-cluster/identity-provider tests were used. The current environment does not provide Docker or ounce-devkit; actual NRO cross-build and hardware validation remain outstanding. Verify rendering, keyboard, TLS trust, microSD persistence, libssh2 compatibility and normal exit on physical Switch 2.

### Physical-console smoke test

Use disposable profiles and public HTTPS preflight targets, without real credentials.

1. Build with `bash switch2.sh` and check the NRO metadata before copying the package to microSD.
2. Launch from HBMenu; verify dashboard layout, controller navigation, software keyboard and normal exit.
3. Create an AWS profile and an Azure profile. Edit cloud setup, save with ZR, reopen each profile and verify that the setup is restored independently.
4. Switch between identity and control-plane preflight cards; check that each retains its own result for the current setup, including failure or cancellation.
5. Clear the setup with ZL and save with ZR; restart and verify persistence. Back up any existing profile file before testing migration.
6. On an approved disposable Azure test tenant, verify Entra check cancellation and expiry before any authorized sign-in. With an approved test identity, select a disposable resource group and check allowed/denied read results, expiry and sign-out. Do not test against production resources.
7. Record firmware, build output and observed behavior, omitting account identifiers and other private data.

These are proposed manual checks, not completed hardware tests.

## Roadmap

- Validate native build, network transports and sign-in against authorized test systems and physical hardware.
- Expand live resource details, enterprise CA and provider identity integration, browser handoff/PKCE.
- Extend GitHub Actions browsing and evaluate native AWS/Azure read-only APIs and Chromium NX2 integration.
- Preserve authorization enforced by the connected server, explicit operations and credential confidentiality.

## Credits

Created by [@amariscalc](https://github.com/amariscalc). Independent community project; not affiliated with Nintendo, AWS, Microsoft or Red Hat.

Development references: [libounce](https://github.com/ouncebrew/libounce), [ounce-devkit](https://github.com/ouncebrew/ounce-devkit), [HomeNX2](https://github.com/amariscalc/HomeNX2), SDL2, libcurl, libssh2, Mbed TLS and DejaVu Sans / Sans Mono. The raster font license is included separately.
