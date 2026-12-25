# DevOpsNX2

**Native DevOps workspace for Nintendo Switch 2 homebrew** · v0.2.0 source preview

DevOpsNX2 is a C++17 and SDL2 application for an existing, working HBMenu environment. It uses libounce, not a browser or Linux. The workspace combines a graphical terminal, connection profiles, custom environments, network diagnostics, offline CLI references, a read-only GitHub repository browser and a GitHub Actions run, job and step monitor, an offline OpenShift/Kubernetes resource explorer, and a live self-authorization review client with three cluster sign-in methods. Public repositories work without credentials; an optional fine-grained GitHub token enables authorized private repository requests. Live AWS, Azure, cluster resource browsing and Chromium NX2 integration remain development goals. It is not a port of the official CLIs, a general shell, or a full SSH client yet.

## Screenshots

These screenshots are desktop renders produced by the same C++ framebuffer renderer used on the console. They show fictional profile names, addresses and fingerprints and do not represent a physical Nintendo Switch 2 run or an authenticated cloud session. Result screenshots are illustrative; SSH handshake states were independently tested with the desktop loopback fixture. The GitHub, Actions, jobs and cluster permission review and sign-in screenshots use fictional data without a network request.

<img src="docs/screenshots/dashboard.png" width="1000" alt="Workspace dashboard with five tools and local readiness indicators">

| Terminal | First launch with unavailable services (illustrative) |
| --- | --- |
| <img src="docs/screenshots/terminal.png" width="640" alt="Native terminal with a local profile context and redesigned sidebar"> | <img src="docs/screenshots/dashboard-first-run.png" width="640" alt="Dashboard with no selected profile and unavailable backends"> |

<img src="docs/screenshots/command-palette.png" width="1000" alt="Command palette filtered to AWS references">

| Prefix search | Recent commands |
| --- | --- |
| <img src="docs/screenshots/command-search.png" width="640" alt="Canonical command suggestions from a prefix"> | <img src="docs/screenshots/command-history.png" width="640" alt="Session-only command history"> |

<img src="docs/screenshots/diagnostics.png" width="1000" alt="Network diagnostics center before any request">

| Illustrative verified HTTPS | Illustrative certificate failure |
| --- | --- |
| <img src="docs/screenshots/diagnostics-success.png" width="640" alt="Illustrative successful HTTPS timings and status"> | <img src="docs/screenshots/diagnostics-failure.png" width="640" alt="Illustrative TLS verification failure with unavailable metrics"> |

| Connection profiles | Profile editor |
| --- | --- |
| <img src="docs/screenshots/profiles.png" width="640" alt="Profile list and selected OpenShift context"> | <img src="docs/screenshots/profile-editor.png" width="640" alt="Editing a local profile"> |

| AWS profile filter | Delete confirmation |
| --- | --- |
| <img src="docs/screenshots/profiles-aws.png" width="640" alt="Provider-filtered AWS profiles with distinct environments"> | <img src="docs/screenshots/profile-delete.png" width="640" alt="Explicit local profile deletion confirmation"> |

<img src="docs/screenshots/ssh-check.png" width="900" alt="SSH lab identity check with fictional IPv4 and SHA256 fingerprint">

| SSH identity verified (illustrative desktop view) | SSH identity mismatch (illustrative desktop view) |
| --- | --- |
| <img src="docs/screenshots/ssh-verified.png" width="640" alt="SSH fingerprint match result with negotiated algorithms"> | <img src="docs/screenshots/ssh-mismatch.png" width="640" alt="SSH fingerprint mismatch that closes the transport"> |

| AWS command reference | OpenShift command reference |
| --- | --- |
| <img src="docs/screenshots/catalog-aws.png" width="640" alt="Offline AWS CLI command reference with illustrative output"> | <img src="docs/screenshots/catalog-openshift.png" width="640" alt="Offline OpenShift CLI command reference"> |

## New in 0.2.0 — cluster authentication methods

Open Clusters → A (Permissions) → Y (Sign in). L/R selects one of three methods, A starts the selected method, X removes the current token, and B returns or cancels an active request. Credentials and method configuration are session-only and tied to the selected API profile, not shared across clusters.

| Method | Configuration and behavior |
| --- | --- |
| Access token | The existing masked keyboard accepts manually supplied tokens (up to 1024 characters). The in-memory session can now accept automatically obtained tokens up to 4096 characters. |
| Username / Password | Enter the exact trusted OpenShift OAuth HTTPS origin and username. The documented `openshift-challenging-client` token response flow first probes for a Basic challenge without sending credentials; only then does A open a masked password prompt. The client accepts a matching OAuth token fragment from the same origin. It never follows redirects or forwards passwords. |
| SSO / OIDC device code | Enter administrator-approved device authorization and token HTTPS endpoints on the same origin, the registered public client ID, and the required scope. ZL selects the token type (OIDC ID token by default, or access token if the cluster is explicitly configured to accept it). Complete sign-in at the displayed verification site using a phone or another trusted device. A requests the result, respecting the server's poll interval, slow-down and expiry. The device code is not shown or saved. |

Password login is deliberately limited to OpenShift installations supporting the documented [challenge/implicit token response](https://docs.redhat.com/en/documentation/openshift_container_platform/4.21/html/authentication_and_authorization/configuring-internal-oauth). Installations requiring interactive or redirected challenges, PKCE-only clients, SSO or MFA must use their supported sign-in flow instead. No passwords are sent to arbitrary redirect targets or collected from SSO webpages.

The [OAuth device authorization grant](https://www.rfc-editor.org/rfc/rfc8628) requires an identity provider that supports device authorization, a public client registered by the administrator, and a cluster configured to accept the resulting token's issuer/audience/type. It is not a universal replacement for the OpenShift browser OAuth flow. Verification URLs with query strings and cross-origin device/token endpoints are not supported in this preview. Only use the code you initiated yourself; do not approve sign-ins initiated by another party. Native embedded browser, authorization-code/PKCE, corporate CA import, automatic discovery, silent refresh and server-side token revocation remain future work.

TLS hostname/certificate verification remains mandatory. Login-related response bodies and redirects are never printed; app-owned credential buffers are cleared on a best-effort basis, not guaranteed erased from the OS or TLS library. The token must still be validated by the actual cluster, so a successful sign-in result is not proof of permission. Leaving review or switching profiles clears the local session. Cluster resource browsing remains offline.

| Access token | OpenShift challenge login |
| --- | --- |
| <img src="docs/screenshots/cluster-login-token.png" width="640" alt="Access token sign-in method"> | <img src="docs/screenshots/cluster-login-password.png" width="640" alt="Simulated password challenge, no credentials"> |

<img src="docs/screenshots/cluster-login-sso.png" width="1000" alt="Fictional SSO device code and verification site; not a real authorization">

## Changes in 0.1.9 — live cluster permission review

The application can ask the cluster authorization API about the connected user's own permissions through a [SelfSubjectAccessReview](https://kubernetes.io/docs/reference/kubernetes-api/definitions/self-subject-access-review-v1-authorization/). It submits only the selected namespace, resource kind and verb. A review does **not** read, create, update or delete that resource, and does not discover projects or list cluster resources. The server is the authority; the app has no hard-coded mapping from an environment category to a user's roles.

1. In Connections, create/select an authorized OpenShift or Kubernetes profile with its trusted API hostname and port (set 6443 explicitly if required). Activate the profile.
2. Open Clusters and press A to open Permissions. The exact HTTPS endpoint is shown before credentials are entered.
3. Press X to enter a known namespace. In 0.2.0, Y opens Sign in, where you may enter a short-lived access token issued for your own account and cluster or use a supported sign-in method. X in Sign in removes the local token. No token is stored in profiles, screenshots or logs. Do not enter production credentials in an unverified build.
4. L/R selects one of seven supported resource kinds; ZL/ZR selects list, get, create, update or delete. A requests one review. There is no automatic permission scan. B cancels an active local request or leaves the screen; leaving clears the session.
5. The result distinguishes Allowed, Not allowed, authentication rejection (401), forbidden review request (403), unavailable API and invalid/failed response. A denied review request is not a denied resource permission. Non-empty evaluation errors or conditional decisions are displayed as unknown. Every change of query clears its previous result.

The review checks a namespace-wide resource kind and verb, not a named object, subresource, selector or admission policy. Named-object permissions may differ; even Allowed does not establish that a later operation will succeed. It does not retrieve Secret values or any resource body. The offline snapshot explorer is unchanged and remains separate.

Transport requires TLS 1.2+, verified hostname and certificate, the bundled CA file, no redirects/proxy/netrc, async DNS and a bounded response. The token is held in an endpoint-bound session and cleared on exit; keyboard and application-owned token buffers are wiped on a best-effort basis, not a guarantee of system-wide memory erasure. Private CA import and token refresh are not implemented. See 0.2.0 for the new device authorization option. The new network path is source-preview only; host tests exercise payload parsing, URL validation and fail-closed initialization using fictional fixtures, not a real authenticated cluster or console.

| Permission review | Illustrative allowed response |
| --- | --- |
| <img src="docs/screenshots/cluster-review.png" width="640" alt="Profile-bound cluster permission review"> | <img src="docs/screenshots/cluster-review-allowed.png" width="640" alt="Fictional authorization review response"> |

<img src="docs/screenshots/cluster-review-denied.png" width="1000" alt="Fictional denial of delete permission; no delete performed">

## Changes in 0.1.8 — expanded cluster resource explorer

- Seven resource tabs: Pods, Deployments, Services, Routes (OpenShift), PVCs, ConfigMaps and Secrets. L/R cycles across every tab.
- Routes show reported admission, host, target service and TLS termination. A route is not contacted or opened automatically; admission is not a reachability test.
- PVCs show phase, requested storage, reported capacity and storage class. ConfigMaps show immutability and key count when present in the approved export. Secrets show name, reported type and immutability only; the offline converter rejects Secret inputs containing `data` or `stringData` and never exports values or keys.
- Permission model: the future direct client must honor the identity and RBAC of the connected user, without hard-coded role assumptions. The offline snapshot supports separate `Listed`, `Forbidden`, `Unavailable` and `Unknown` states; an empty successfully listed resource set is different from denied or unavailable access. These states are source-supplied records, not live permission checks or proof of authorization. Demo access states are fictional. The converter records list presence only; it cannot infer a denial from absent resources.
- `DEVOPSNX2_CLUSTER_V2` adds R / V / C / E resource rows and optional A (access observation) rows. V1 files remain readable. The new importer rejects inconsistent access observations and resource rows. Limits are unchanged (64 KiB, 32 namespaces, 256 resource rows).
- The resource explorer remains an offline snapshot viewer; the separate live review screen was introduced in 0.1.9. Do not copy raw Secret manifests or sensitive ConfigMaps to the SD card. The data-minimized format is intentional for offline storage, not a claim that the user's live permissions have been evaluated.

| OpenShift routes | Persistent volume claims |
| --- | --- |
| <img src="docs/screenshots/cluster-routes.png" width="640" alt="Fictional routes with admission, host and TLS"> | <img src="docs/screenshots/cluster-pvcs.png" width="640" alt="Fictional PVC storage information"> |

| ConfigMaps | Secrets metadata |
| --- | --- |
| <img src="docs/screenshots/cluster-configmaps.png" width="640" alt="ConfigMap metadata and count"> | <img src="docs/screenshots/cluster-secrets.png" width="640" alt="Secret metadata without values"> |

<img src="docs/screenshots/cluster-access-denied.png" width="1000" alt="Illustrative recorded permission denial, distinct from an empty list">

### V2 offline format

Additional tab-separated rows (namespace declarations must come first):

- R: namespace, name, admission, host or -, target service or -, TLS termination.
- V: namespace, name, phase, requested quantity or -, reported capacity or -, class or -.
- C: namespace, name, immutability, key count or -.
- E: namespace, name, immutability, known type / Custom / Unknown; no key or value fields.
- A: namespace, resource code (P/D/S/R/V/C/E), observation (Listed/Forbidden/Unavailable/Unknown).

Use an approved metadata-only source for Secret records. Never treat a missing record as a permission denial, and never infer authorization from a local file.

## Changes in 0.1.7 — OpenShift / Kubernetes resource explorer

- Open Clusters from the sidebar, press Y on the workspace dashboard, or enter `cluster` in the terminal.
- The initial view is explicitly marked DEMO DATA and shows fictional development, preproduction and production namespaces. ZL/ZR switches namespace, L/R switches Pods, Deployments and Services, Up/Down browses resources, X loads a local snapshot, Y restores the demo, and B returns.
- Pod summaries show the API phase and ready container count; deployment summaries show ready/desired replicas (including scaled-to-zero); service summaries show type and the number of declared ports. These are snapshot values, not live health checks. The browser does not infer reachability from a service type or readiness from a Running pod phase alone.
- Import `sdmc:/switch/DevOpsNX2/cluster.tsv` explicitly with X. The file is bounded to 64 KiB, 32 namespaces, and 256 resource rows, with strict type/name/count/namespace checks. Invalid input never replaces the current snapshot.
- The optional `tools/cluster_snapshot.py` converter reads an already exported Kubernetes/OpenShift JSON List for one authorized namespace. It writes only a minimal summary: names, types, phase and counts. It does not access kubeconfig, execute kubectl, read Secrets, or contact any server. Raw manifests can themselves contain sensitive data; review and handle them on a trusted machine and copy only the minimal reviewed TSV to the microSD.
- In 0.1.7 the console did not connect to real clusters. The separate 0.1.9 authorization review is the first authenticated cluster API path; remote resource enumeration, logs and changes remain unimplemented.

| Pods | Deployments |
| --- | --- |
| <img src="docs/screenshots/cluster-pods.png" width="640" alt="Fictional pods and ready container counts"> | <img src="docs/screenshots/cluster-deployments.png" width="640" alt="Fictional deployment replica readiness"> |

<img src="docs/screenshots/cluster-services.png" width="1000" alt="Fictional service types and declared port counts">

### Import an approved offline snapshot

On a trusted workstation, use an already authorized, reviewed JSON export for a single namespace, then run:

```bash
python3 tools/cluster_snapshot.py --namespace demo-dev --input approved-resources.json --output cluster.tsv
```

The converter refuses unsupported resource kinds and an existing output file; it does not fetch anything. Copy the reviewed `cluster.tsv` to `switch/DevOpsNX2/` on the microSD and press X in Clusters. Names and counts can still be sensitive; do not commit real snapshots to a public repository.

Format reference: `DEVOPSNX2_CLUSTER_V1` header, followed by tab-separated rows. Namespace declarations must precede their resources. N = namespace; P = namespace, name, phase, ready, total; D = namespace, name, ready, desired; S = namespace, name, service type, port count. This is a local summary format, not a kubeconfig or Kubernetes manifest. See the [Kubernetes API reference](https://kubernetes.io/docs/reference/kubernetes-api/) and [OpenShift project API](https://docs.redhat.com/en/documentation/openshift_container_platform/4.19/html/project_apis/project-apis).

## Changes in 0.1.6 — repository-scoped GitHub session

- Public access remains the default. Choose an exact `owner/repository` with X in GitHub or Actions, then use ZL to enter a fine-grained personal access token in the libounce password keyboard. The token is not displayed in the workspace or copied into terminal history or profile data. The screen says "Token loaded", not "Authenticated"; A explicitly starts the next request.
- Create a short-lived [fine-grained personal access token](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/managing-your-personal-access-tokens) on a trusted device. Select only your authorized repository, with **Metadata: Read-only** and **Actions: Read-only**. Do not grant write or administrative permissions. GitHub enforces the real token scope; the app validates format and repository binding, not permissions or expiration. Organizational approval may be required.
- The token is sent only to the fixed verified HTTPS GitHub API host using libcurl bearer authentication, with GET requests, no redirects, proxy or netrc. Repository and workflow response identity is still validated. Private data is accepted only when a session token was attached.
- ZL removes the token and clears the displayed repository and Actions results. Editing the repository or leaving GitHub also clears the token and cached view data. The app uses a non-copyable fixed RAM buffer and explicitly overwrites its own token and keyboard buffers; no credential is persisted. libcurl and the operating system may hold temporary internal copies that the application cannot guarantee to erase. This is a homebrew preview, not a hardened credential vault.
- A 401 reports authentication rejection; 403/429 report permission or rate-limit errors; 404 may indicate missing access. No retry or public fallback occurs automatically. B only cancels the local request. Never enter production credentials into an unverified build or share a token in screenshots, issues or logs.
- Offline tests use synthetic token-like strings only, checking repository isolation, malformed token rejection, explicit wiping, authenticated parser mode and fail-closed initialization. No real token, live private API request or hardware password-keyboard execution was used to test this release.

| Session ready (illustrative) | Authentication rejection (illustrative) |
| --- | --- |
| <img src="docs/screenshots/github-session.png" width="640" alt="Repository-scoped session status without displaying token"> | <img src="docs/screenshots/github-auth-error.png" width="640" alt="Simulated authentication rejection with token hidden"> |

## Changes in 0.1.5 — workflow jobs and steps

- In the Actions run list, select a run with Up/Down and press ZR to fetch its jobs. B returns to the cached run list without another request. A refreshes the selected run's jobs; B cancels an active local request.
- In the job view, L/R selects among the first five jobs of the latest attempt; Up/Down selects and scrolls through the selected job's steps, five per screen. Results include job and step names, status, conclusion, elapsed time and the selected step's UTC start/end timestamps.
- Job and step elapsed time is computed from `started_at` and `completed_at` for completed items. Missing or invalid timestamps display a dash. It is not a billable-duration calculation.
- The [public workflow jobs endpoint](https://docs.github.com/en/rest/actions/workflow-jobs#list-jobs-for-a-workflow-run) receives the validated repository identifier and numeric run ID obtained from the public run list. Responses must match that run ID. The first page is bounded to five jobs, 200 steps per job and 512 KiB per response; oversized or malformed responses are rejected.
- No credentials, remote mutation, job logs, artifacts or automatic polling. The previous run list is unchanged on job lookup failure or cancellation. Desktop parser and rendering tests cover valid and invalid responses, missing times, empty lists and response bounds.
- These renders contain fictional example data. The live API and actual Switch 2 build still require verification.

| Job browser | Sample selected step |
| --- | --- |
| <img src="docs/screenshots/jobs.png" width="640" alt="Workflow job monitor before fetching"> | <img src="docs/screenshots/jobs-result.png" width="640" alt="Illustrative job and step details with timing"> |

<img src="docs/screenshots/jobs-failure.png" width="1000" alt="Illustrative build failure showing the selected failing step">

## Changes in 0.1.4 — GitHub Actions run monitor

- Open GitHub and press Y to switch between Repository and Actions, or enter `actions` in the terminal. The repository identifier is shared between these views for the current session.
- Press X to enter a public `owner/repository`; A fetches or refreshes up to five recent runs (first API page). Up/Down selects a run for details. B cancels an active request or returns; Y switches views when idle.
- The run list shows the workflow name, branch, number and reported outcome. Details show the event, status, conclusion, start and last update (UTC), and an approximate elapsed time for completed runs only. The estimate is the difference between `run_started_at` and `updated_at`; it is not the exact execution or billable duration and may include other delays. Missing or invalid times and unfinished runs display a dash.
- Uses the [GitHub REST list workflow runs endpoint](https://docs.github.com/en/rest/actions/workflow-runs#list-workflow-runs-for-a-repository), with a fixed host, GET only, verified HTTPS, no redirects or tokens, and a 512 KiB response limit. The request starts only on explicit input. Provided repository identities are checked against the public target before runs are displayed.
- Run results are session-only. Empty repositories, HTTP errors, malformed responses and unavailable TLS are handled separately. In 0.1.4 there was no automatic polling, pagination beyond the first five results, job log download, rerun, dispatch, cancellation of remote jobs, or private access.
- Host-side tests cover valid and invalid workflow responses, nullable outcomes, target identity, result bounds, timestamp estimates and fail-closed initialization. The actual live API request and physical Switch 2 behavior have not been verified.

| Actions monitor | Sample successful run |
| --- | --- |
| <img src="docs/screenshots/actions.png" width="640" alt="GitHub Actions monitor before fetching public runs"> | <img src="docs/screenshots/actions-result.png" width="640" alt="Illustrative GitHub Actions workflow list and selected successful run"> |

<img src="docs/screenshots/actions-failure.png" width="1000" alt="Illustrative selected failed workflow, timestamps and estimated elapsed time">

## Changes in 0.1.3 — public GitHub repository browser

- Open GitHub from the sidebar, press X on the workspace dashboard, or enter `github` in the terminal.
- Press X to enter a public `owner/repository` identifier (for example, `amariscalc/DevOpsNX2`), then A to fetch metadata. B cancels an active request or returns to the previous screen.
- View repository name, description, default branch, language, stars, forks and open issues (including pull requests).
- Uses the [GitHub REST repository endpoint](https://docs.github.com/en/rest/repos/repos#get-a-repository), with no credentials, redirects or user-provided URLs. The fixed HTTPS host is `api.github.com`; certificate and hostname checks, asynchronous DNS, a 10-second timeout and a bounded 128 KiB response are required.
- Repository identifiers and results remain session-only. HTTP errors, rate limits, unavailable TLS and unexpected metadata produce an error rather than displaying a successful result. No requests are initiated automatically.
- In 0.1.3, GitHub Actions and Chromium NX2 were planned adapters. No workflow execution, private repository access or authentication was implemented.
- Desktop tests cover identifier validation, JSON parsing, malformed responses, private repository rejection and fail-closed initialization. A live API request and physical-console behavior have not been verified.

| Public repository lookup | Example result (fictional) |
| --- | --- |
| <img src="docs/screenshots/github.png" width="640" alt="GitHub public repository browser before a request"> | <img src="docs/screenshots/github-result.png" width="640" alt="Illustrative GitHub metadata result with repository statistics"> |

## Changes in 0.1.2 — connection and environment manager

- Three persistent default categories: Certification/Development, Preproduction and Production. Create up to 64 categories in total; custom names support printable ASCII and Latin-1 accented letters (including Spanish).
- Stable category IDs preserve assignments on rename. Choose a color, toggle critical status (Production always remains critical), and delete unused custom categories after confirmation. Built-in categories are retained.
- Independent provider and environment filters; the selected profile retains its original storage index even after filtering.
- Optional host and port metadata per profile. SSH defaults to port 22, other service types to HTTPS/443. Hostnames/IPv4 only: no URL userinfo, paths or query strings. No requests are issued to configured hosts.
- Profiles for GitHub, GitHub Actions and Chromium NX2 can be created as metadata. An integration descriptor registry distinguishes those planned adapters from active capabilities; in 0.1.2, no GitHub API calls, workflow mutations, or browser launch were implemented.
- Backward-compatible migration: legacy Lab/Development/Test map to Certification/Development, Staging to Preproduction, Production to Production. The old file is not overwritten until a successful explicit save.
- Expanded UTF-8 Latin-1 glyph atlas and native category screen; local test coverage for persistence, migration, filtering, stable IDs, deletion protection and host validation.

### Categories and connection screenshots

| Category manager | Production filter |
| --- | --- |
| <img src="docs/screenshots/environments.png" width="640" alt="Persistent environment categories, including a custom accented name"> | <img src="docs/screenshots/profiles-production.png" width="640" alt="Production filter and critical connection metadata"> |

## Changes in 0.1.1 — terminal command palette

- Native command palette accessible with D-pad Right from the terminal, and a recent-command view with D-pad Left. Both are disabled while HTTPS is running.
- Eight groups: All, Local, SSH, AWS, Azure, OpenShift, Kubernetes and Recent. L/R cycles groups, Up/Down selects and A uses the selected command.
- X opens the system keyboard for prefix search. In the terminal, an exact recognized command runs as before; an incomplete matching prefix opens the suggestion list. Search does not execute a suggested command until A is pressed.
- Provider references remain offline and are explicitly labelled with their purpose and prerequisites.
- Session-only recent history holds at most 12 distinct canonical commands, most recent first. Unknown text, search prefixes, clear and exit are excluded. Y clears the history from the Recent group.
- Canonical command echo and history are restricted to the same predefined public commands and reference strings. Arbitrary input is neither echoed nor retained by the palette; nothing is written to storage.
- Three new rendered screenshots and tests for exact matching, prefix search, grouping, recent history bounds, deduplication and unknown-input rejection.

No authenticated cloud sessions, arbitrary shell execution or credential entry were implemented in 0.1.1.

## Changes in 0.1.0 — network diagnostics center

- Dedicated native Network diagnostics screen accessible from the dashboard, sidebar or the `diagnostics` terminal command.
- Refresh the local IPv4 through the platform network information service with Y. Press A to explicitly start a verified HTTPS HEAD request to the fixed public endpoint `https://example.com/`. B cancels an active check or returns to the originating view.
- Structured diagnostic state shared with the existing terminal probe: idle, running, completed, failed, cancelled and unavailable. It preserves the final observation even after curl handles are cleaned up.
- DNS, TCP and TLS cards show cumulative elapsed milliseconds from the request start when reported by curl; the HTTP card shows the actual response code. Missing timings are shown as dashes, not invented measurements.
- The result panel shows total elapsed time, curl result code and certificate/hostname verification status. HTTP response status is not a test of cloud authentication, and a non-2xx response does not imply TLS failed.
- The graphical check requires asynchronous DNS; builds without it fail closed and the existing explicit `tls sync` command remains the separate blocking fallback. No checks are started automatically, no arbitrary hosts or credentials are accepted.
- Added three reproducible screenshots (idle, illustrative success, illustrative certificate failure), expanded lifecycle tests, and a five-tool dashboard with six-view sidebar.

The graphics show sample results only. Offline tests exercise initialization, cancellation and reset without contacting the endpoint; the actual Switch 2 TLS handshake is still unverified.

## Changes in 0.0.9 — provider profile browser

- Redesigned profile browser with six service tabs, provider-specific color accents and original text-based icons for SSH, AWS, Azure, OpenShift and Kubernetes.
- L/R switches filters; Up/Down navigates a paginated list of up to four visible profile cards. Touch can select a filter or a row when SDL supplies finger events.
- The details panel shows the provider, environment, name and active context. A selected context is still only local metadata, not an authenticated connection.
- New profiles default to the selected provider filter. Editing a profile into a different provider automatically returns to All services so the saved profile remains visible.
- Filtered indices resolve to actual storage indices before any edit, activation or confirmed deletion. Empty filters, pagination, selection after deletion, and invalid filter indices are covered by host-side tests.
- A dedicated confirmation view displays the exact selected profile before deletion; touch selection and navigation are disabled while editing or confirming.
- Two additional screenshots demonstrate provider filtering and deletion confirmation. All screenshots have been regenerated.

Existing TSV profile files remain compatible; no credentials, endpoints, authentication or cloud requests are added.

## Changes in 0.0.8 — workspace dashboard

- The application now starts on an Overview dashboard instead of the terminal.
- Four large, controller-friendly tool cards: Terminal, Connection profiles, CLI library and SSH identity.
- Runtime indicators display socket initialization, HTTPS backend initialization, and the selected local context. These are **not** tests of Internet connectivity, certificate trust or cloud authentication.
- Profile count, read-only status, current service/environment and SSH backend availability are shown without performing network requests.
- D-pad navigation across the 2 × 2 tool grid, A to open, and experimental touch access to cards and the persistent five-view sidebar.
- B returns from the terminal to the dashboard (or cancels an active HTTPS check first). Press B in a tool to return to its originating dashboard or terminal; catalog selection still shows the reference in the terminal.
- Dashboard navigation geometry and text rendering are covered by host tests; two new dashboard screenshots show populated and unavailable states.

No new cloud or SSH authentication features are introduced. The dashboard never starts checks automatically.

## Changes in 0.0.7 — interface refresh

- A unified dark workspace with a persistent sidebar, rounded cards, a readable command area and consistent cyan selection outlines.
- Antialiased embedded DejaVu Sans typography for labels and headings, with DejaVu Sans Mono for terminal output and technical values. No runtime font dependency.
- Four clearly separated views: Terminal, Profiles, CLI library and SSH identity.
- Context-specific controller hints, clearer profile and SSH forms, semantic result colors and improved text clipping.
- Quick access from the terminal through Minus (Profiles), ZL (CLI library) and ZR (SSH). Experimental touch navigation switches sections when SDL sends finger events; it is disabled during an active check or profile edit/delete confirmation.
- Eight screenshots were regenerated by the shared renderer. New host tests cover raster blending, font metrics, clipping, navigation hitboxes and all four screens.

This is a presentation and interaction update; authentication and cloud command execution are unchanged and are not implemented. Touch input, rendering and performance still need to be verified on physical hardware.

## Changes in 0.0.6

<img src="icon.jpg" width="120" alt="DevOpsNX2 original HBMenu application icon">

- Original 256 × 256 HBMenu JPEG icon, embedded in the NRO during the build.
- Offline graphical CLI reference catalog for AWS, Azure, OpenShift and Kubernetes. Nine predefined, read-only command references include purpose, prerequisites and clearly fictional sample output.
- Press ZL from the terminal or enter `catalog` to browse references. Selecting a command transfers the reference text to the local terminal. An exact supported CLI command entered in the local terminal displays the same reference.
- Active AWS, Azure, OpenShift or Kubernetes metadata profiles preselect the corresponding catalog tab.
- Post-build structural validation checks NRO and asset headers, asset bounds, the exact embedded icon, NACP title/author/version and presence of ROMFS.
- Six synthetic metadata validation cases and expanded dispatcher tests.

The catalog is **not a cloud CLI or emulator**: it never executes a cloud command, sends requests, signs in or displays actual account data.

## Changes in 0.0.5

- Explicit SSH result states: verified, mismatch, failed, cancelled and timeout.
- Elapsed time in milliseconds and negotiated key exchange / host-key algorithms following a successful verification. Editing either input clears the previous result.
- Real, controlled **desktop loopback integration tests** against an isolated OpenSSH fixture. A fresh temporary host key is generated for each test run. Authentication is disabled, no credentials are used, and the fixture is removed afterward.
- Four integration cases passed using libssh2 1.11.1 on Linux: matching pin, mismatching pin, cancellation and timeout. These results validate the desktop transport, not the Switch port.
- The loopback test entry point is compiled only for the test executable and is excluded from console builds. Production checks still require a manually entered RFC1918 IPv4 and port 22.
- Six reproducible README screenshots, including verified and mismatched identity results.

## Changes in 0.0.4

- Optional native libssh2 transport from the official [devkitPro switch-libssh2 portlib](https://github.com/devkitPro/pacman-packages/blob/master/switch/libssh2/PKGBUILD).
- Manual SSH identity test for one explicitly authorized RFC1918 IPv4 lab server on port 22, without DNS, credentials or command execution.
- Nonblocking socket and handshake, eight-second deadline, cancellation, and strict comparison against a separately obtained OpenSSH-style SHA256 host-key fingerprint.
- Modern key exchange and host-key algorithm preferences, no fallback to legacy algorithms. An incompatible backend/server fails closed.
- New SSH screen, runtime status, and offline fingerprint validation tests.

This is an experimental **identity check**, not an authenticated SSH session. No login, shell, file transfer or arbitrary command execution is implemented.

## Changes in 0.0.3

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
- Separate provider registry for SSH, AWS, Azure, OpenShift and Kubernetes. Cloud modules are labelled **planned**; no cloud requests are made. SSH offers only the separate lab identity check.
- No command history or credentials written to storage; arbitrary command input is not echoed.

## Build for Nintendo Switch 2

Linux or WSL2, Docker, and a working local `ounce-devkit` image are required. The script checks libounce, installs missing devkitPro portlibs, embeds the Docker image's public CA bundle in ROMFS and builds the NRO. Refresh the image's certificate package through its supported update process if needed.

```bash
git clone https://github.com/amariscalc/DevOpsNX2.git
cd DevOpsNX2
bash switch2.sh 2>&1 | tee build-018.log
```

The script installs `switch-libssh2` when needed. If the optional portlib is incompatible with your SDK, build without SSH using `ENABLE_SSH=0 bash switch2.sh`. Other features remain available.

To use a different local image: `IMAGE=my-image:tag bash switch2.sh`.

The script checks the NRO icon, metadata and ROMFS presence before copying the binary to the distribution directory. If this check fails, see the build log; the previously distributed file (if present) is not updated.

Copy `dist/switch/DevOpsNX2/DevOpsNX2.nro` to `sdmc:/switch/DevOpsNX2/DevOpsNX2.nro`, then launch it from HBMenu. No configuration is necessary. A working HBMenu and network access are prerequisites; this app does not install or modify system software.

## Controls

### Overview dashboard

| Input | Action |
| --- | --- |
| D-pad | Move between five tool cards |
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
| `providers` | List planned service modules |
| `catalog` | Open graphical offline CLI reference catalog |
| `github` | Open public GitHub repository browser |
| `actions` | Open GitHub Actions run monitor |
| `cluster` | Open OpenShift/Kubernetes explorer and permission review |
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

The profile file is `sdmc:/switch/DevOpsNX2/profiles.tsv` (format 2). It stores categories and local profile names, service, category ID, optional host and port. Active profile and filters are session-only. The profile manager does not accept credentials. Host metadata must not contain secrets or URLs. Profile labels remain 32 ASCII letters/digits/spaces/underscores/hyphens; category names are up to 48 UTF-8 bytes with Latin-1 letters supported. The first successful explicit save upgrades a legacy format 1 file. A temporary file and rename are used; failed saves leave the active in-memory store unchanged, and an invalid existing file is kept read-only. Physical microSD behavior needs validation.


## Architecture

- `src/main.cpp`: controller, native keyboard, SDL2 renderer and bounded terminal output.
- `src/core.cpp`: exact-match command dispatcher, independent of platform and networking.
- `src/command_palette.cpp`: canonical command allowlist, provider groups, prefix suggestions and bounded session history.
- `src/providers.cpp`: provider descriptions and extension points.
- `src/diagnostics.cpp`: local network and fixed HTTPS checks.
- `src/diagnostic_state.hpp`: platform-independent diagnostic snapshot used by the terminal probe and graphical renderer.
- `src/catalog.cpp`: local command reference data and exact-match lookup.
- `src/ssh_probe.cpp`: manual SSH handshake and strict host-key verification.
- `src/profiles.cpp`: local validated profile storage and independently testable filtered profile navigation.
- `src/ui.cpp`: shared 1280 × 720 framebuffer drawing.
- `src/integrations.hpp`: extension registry for the public GitHub and Actions adapters and planned Chromium NX2 adapter.
- `src/github_lookup.cpp`, `src/github_state.hpp`: bounded GitHub metadata, workflow run and job transport, strict identifier validation, JSON parsing and session state.
- `src/cluster_snapshot.cpp`: bounded offline snapshot parser and namespace/resource navigation.
- `src/cluster_access.cpp`: explicit authorization review query and strict result interpretation.
- `src/cluster_review.cpp`: endpoint-bound session and cancellable verified TLS review transport.
- `src/cluster_login.cpp`: cancellable HTTPS login state machine, OpenShift Basic challenge flow and device authorization; credential material is never part of the view model.
- `tools/cluster_snapshot.py`: local summary conversion of approved resource lists.
- `src/github_session.cpp`: non-copyable, repository-bound session credential and explicit buffer wiping.
- `src/github_state.cpp`: portable UTC timestamp validation and run/job/step elapsed time.
- `src/font_atlas.hpp`: embedded antialiased ASCII and accented Latin-1 fonts; see `FONT-LICENSE.txt`.
- `tools/make_fonts.py`: reproducible font atlas generator (optional; Python Pillow and DejaVu fonts required).

## Roadmap

1. Validate rendering, keyboard, TLS trust and normal exit on physical Switch 2.
2. Validate asynchronous curl support and local profile persistence on hardware.
3. Validate the SSH identity check on hardware; desktop loopback integration is complete.
4. Validate the public GitHub repository and Actions run browsers on hardware, including job/step detail, then validate the optional fine-grained token session and evaluate pagination.
5. Evaluate Chromium NX2 compatibility and a separate browser handoff; do not assume an embeddable engine or supported launcher.
6. Extend the cluster permission review with authorized project discovery, resource browsing and enterprise CA/identity integration; evaluate read-only AWS and Azure APIs.

Future integrations must validate TLS, verify identities, follow least-privilege policies and avoid persistent plaintext credentials. Use only systems for which you have permission.

## Test status

```bash
bash tests/run.sh
```

The 27 host-side dispatcher checks, diagnostic lifecycle tests, profile validation/persistence checks and offline SSH tests with and without libssh2 enabled pass. Offline tests send no network requests. The separate optional integration test connects exclusively to its own loopback fixture; the actual desktop handshake, pin comparison, cancellation and timeout passed. Six synthetic NRO metadata checks, framebuffer/navigation tests and command-palette/history privacy tests also pass. GitHub repository, runs, jobs, steps, session scoping, timing and fail-closed initialization tests also pass. Cluster V1/V2 snapshot validation, access-observation handling, browsing and offline conversion tests also pass. Cluster self-review request and result fixtures, endpoint scoping and missing-CA handling also pass. Cluster login fixtures cover origin validation, token response parsing, device authorization data, pending/slow-down responses and fail-closed initialization. No live identity provider or authenticated cluster test was run. Recreate the forty-four README screenshots with `bash tools/screenshots.sh` (C++17 compiler and Python Pillow required). Run the optional real-handshake integration test with OpenSSH server, ssh-keygen, Python 3 and host libssh2 development files:

```bash
bash tests/ssh_integration.sh
```

The test uses temporary files, an ephemeral loopback listening socket, and no existing SSH server or external address. It doesn't authenticate or run any remote command. If the environment cannot run OpenSSH in isolated mode, the integration script fails explicitly rather than claiming success.

The Switch 2 cross-build and hardware behavior are **not verified** here: this environment does not have Docker or ounce-devkit. In particular, verify SDL2 texture rendering, touch events, applet availability, TLS trust, profile persistence on microSD, libssh2 link compatibility and lab handshake, and return to HBMenu on the console. The custom icon and post-build metadata check are implemented; actual NRO packaging has not yet been verified because no cross-build is available here.

## Verify an NRO independently

```bash
python3 tools/check_nro.py dist/switch/DevOpsNX2/DevOpsNX2.nro
```

This checks structure and metadata, not execution correctness or trust of the ROMFS contents. Regenerate the icon with `python3 tools/make_icon.py` (Pillow required).

## Credits

Created by [Alberto Antonio Mariscal Casado](https://github.com/amariscalc). Independent community project; not affiliated with Nintendo, AWS, Microsoft or Red Hat.

Development references: [libounce](https://github.com/ouncebrew/libounce), [ounce-devkit](https://github.com/ouncebrew/ounce-devkit), [HomeNX2](https://github.com/amariscalc/HomeNX2), SDL2, libcurl, libssh2, Mbed TLS and DejaVu Sans / Sans Mono. The raster font license is included separately.
