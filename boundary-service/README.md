# Zmanim boundary display

This Pi service renders the existing full-screen Liquid template with the
canonical `scripts/zmanim_transform.js`, then serves the Redirect plugin's
`filename`, `url` and `refresh_rate` response. It binds only to
`127.0.0.1:8794`; the public allowlist in `abie.live` exposes `/trmnl/display`,
`/trmnl/health` and content-addressed PNGs at `zmanim.abie.live`.

## Timing and failure behavior

The opt-in `transitionMetadata` transform option reports an ISO timestamp for
the earliest selected event expiry, period change, sunset/date change or local
midnight. It does not change the normal plugin output. Event rows expire one
millisecond after their inclusive boundary. Midnight uses Milwaukee civil time,
not a 24-hour duration across DST. Both transform copies must stay identical.

The worker pre-renders the next screen when the transition is within 16 minutes.
Weather Mamish and lunar phase appear side by side at every refresh.
The score uses the same
pinned `score.js` as `abie.live/weather-mamish`, including its clothing labels, Fahrenheit
units and Open-Meteo request. The Mamish tile checks every five minutes at the
same coordinates Weather Mamish uses for Milwaukee ZIP 53216. Missing/invalid weather or a reading at
least 60 minutes old shows the clothing rating as unavailable. A displayed score also expires at
that freshness boundary. Source updates rebuild future frames when their content
or expiry changes. The separate weather tile continues to show the Milwaukee Tempest station.

HTTP requests only select a ready image: they do not fetch sources or launch a
renderer. Device sleep is capped at 15 minutes for weather, or shortened to the
next boundary plus three seconds. Redirect's 60-second minimum and device clock,
network and e-ink latency preclude an exact-second guarantee. Once a frame's
boundary passes, it cannot be served; a missing next image displays a clear
refresh-delay screen and requests a 60-second retry. Restart regenerates images
from the retained data and current code. Cached solar data is accepted only when
the canonical transform finds the actual current day. Images expire from disk
after two days, except active/fallback frames.

Hebcal solar/calendar data is fetched independently every six hours with current
and future civil dates. A private Python helper reads only weather, AQI and lunar
inputs from the existing Zmanim merge every 15 minutes; account/device metadata
is discarded. Weather retains the canonical three-hour freshness check. The
source helper uses the existing `TRMNL_REFRESH_ALIAS` bearer credential for
both the refresh and the merge_variables GET in one HTTPS session. It never
uses the editor MCP key. A rejected refresh or incomplete merge reports
delayed sources and leaves the last complete input in place. A queued refresh is asynchronous.
The helper waits up to eight seconds after acceptance before its single read,
shortening the wait if the refresh request consumes the first 20 seconds.
Previous observations remain subject to their own freshness checks.
Each address gets two seconds to connect, so an unreachable IPv6 route can
fall through to IPv4 within the helper deadline. The response timeouts are
20 seconds for refresh and 25 seconds for the read. Ambiguous refresh
submissions are not replayed.

**Activation gate:** keep the original playlist item visible until both the
Redirect image is verified and ongoing source refresh is configured. A hidden
merged plugin does not continue scheduled source updates by itself. A legacy
`user_` account key can create/configure Redirect but cannot add playlist items
or call the current refresh API. Use a current account key with `read`
and `content` access to the existing source/merge plugins and this device, or
complete the playlist setup in the signed-in UI. Do not bypass these limits.
The runtime key stays in the existing shared credential store; only its alias
belongs in `/etc/trmnl-boundary.env`.

## Installation and release

1. Run `npm test` and `python3 -B -m unittest discover -s boundary-service` in the parent, then inspect an actual Pi-rendered 800x480 1-bit PNG.
   Commit/push the plugin mirror, parent tooling and `abie.live` routing change.
   Verify clean Pi checkouts, then fetch/pull `main --ff-only` (never overwrite
   the historical dirty `/var/www/trmnl-zmanim` checkout).
2. Back up existing `/usr/local/lib/trmnl-boundary`, its systemd unit,
   `/etc/trmnl-boundary.env` if present, and the Zmanim nginx vhost into a private
   timestamped `/home/xander/deploy-backups` directory. Record source commits
   and file hashes. Save the current TRMNL plugin settings, markup and playlist.
3. Install Debian `chromium`, `fonts-noto-core` and ImageMagick (`convert`).
   Stage `boundary-service/`, `scripts/zmanim_transform.js` and
   `plugins/zmanim/src/full.liquid` under `/usr/local/lib/trmnl-boundary`, retaining
   that relative structure. Run `npm ci --omit=dev` in `boundary-service` using a
   task-owned npm cache. Do not change global npm-cache ownership.
4. Create `/var/lib/trmnl-boundary` owned by `xander`, mode 0700. Run
   `node boundary-service/assets.cjs /var/lib/trmnl-boundary/assets` as that user.
   This downloads the pinned official TRMNL Framework 3.4.6 and embeds its fonts
   locally. Generated assets, input caches and rendered files are runtime-only.
5. The existing Pi `/home/xander/.shared-credentials.env` unlocks its existing
   shared store through `start.sh`. Never pass this shell-format unlock file
   to systemd `EnvironmentFile`: invalid assignments can be logged verbatim.
   Set
   `TRMNL_REFRESH_ALIAS=<approved-current-account-key-alias>` in the required
   root-owned `/etc/trmnl-boundary.env`; never put the value there. This key must
   already be installed through the documented credential workflow.
6. Install `trmnl-boundary.service` into `/etc/systemd/system`, daemon-reload and
   enable/start only that service. Chromium retains its sandbox and runs as the
   unprivileged user. The service has a 900 MB memory limit, 256-task limit and
   read-only source/home filesystem; only its state and private temp are writable.
7. Back up, install and `nginx -t` the tracked
   `abie.live/deploy/nginx/zmanim.abie.live.conf`, then reload nginx. No DNS or
   tunnel change is needed. Run that repo's security checks at origin/public.
8. Configure Redirect's `url` to `https://zmanim.abie.live/trmnl/display`.
   Add it to device 27064 only after validation; hide original item 887709 without
   deleting it. Keep the existing merge plugin 140532 and its dependencies.
   Disable "Wait for the next update" if it overrides Redirect's timing.
   Verify settings/readback, the served device image and a new hardware check-in.
   HTTP success and a check-in are not a photograph of the physical panel.

## Scoring updates

Commit the canonical `abie.live/weather-mamish/score.js` first, then run
`node scripts/vendor_mamish.cjs` from the TRMNL parent and commit the generated
module and `source.json`. `--check` checks parity with the sibling checkout.
Include `boundary-service/vendor/` in deployment; the Pi does not load scoring
code from another repository or the network at runtime. The active Redirect renderer supplies the clothing rating alongside the lunar data.

## Checks and rollback

- `curl -fsS http://127.0.0.1:8794/trmnl/health`
- `curl -fsS https://zmanim.abie.live/trmnl/display`
- `systemctl status trmnl-boundary.service`
- `journalctl -u trmnl-boundary.service`: display requests record time, image hash,
  target transition and fallback status, never credentials or source payloads.
- Confirm forbidden routes such as `/trmnl/input.json` return 404; the service
  accepts only GET/HEAD. PNG replies have a correct Content-Length.
- Restore original visible playlist item 887709 and hide Redirect for immediate
  display rollback. Restore backed-up service/source/vhost files as needed,
  validate nginx before reload, and restart only this service. Keep backups.

## Installed state (November 15, 2026)

The service and HTTPS endpoint are installed and verified. Redirect instance
`541366` is the sole visible playlist item (`908391`) on device `27064`.
Original item `887709` is hidden and retained for rollback. The Pi uses encrypted
credential alias `trmnl:boundary_api` to refresh the original merged plugin and
its sources every 15 minutes, even while hidden. The owner explicitly requested
full account access for this separate key; the legacy key remains unchanged.
`waits_for_next_render` is disabled so it cannot extend Redirect's wake timing.
The existing midnight–5:30 AM device sleep schedule is preserved.

Validation: 265 Node tests passed; actual Pi rendering switched Latest Melave
Malka to tomorrow's Earliest Daven across a simulated timestamp boundary; public
PNG is 800x480, 1-bit, with correct Content-Length. All 74 origin security checks
passed. Public checks passed 79/81; the two failures are unrelated existing
AltRainbow Ally routes returning 502. On November 15 the device checked in at 9:45:50 AM Central through Redirect,
and nginx recorded its successful 5,999-byte image download two seconds later.
TRMNL accepted a 796-second sleep, scheduling the next check-in for 9:59:07 AM,
about four seconds after Tefilla's 9:59:03 boundary. The hidden merged source also
completed an explicit API refresh. This proves image delivery and accepted wake
timing, not a photograph of the panel or a subsequently observed transition.
Source backups and detailed receipts stay local.

## Rendering on Abie-mini

The Pi still owns sources, frame selection, deadlines, one-bit conversion and
HTTP delivery. With `TRMNL_MAC_RENDER=1` the renderer sends one bounded
display payload to Abie-mini through the existing noninteractive SSH alias.
The Mac runs an offline headless WebKit page, returns an 800×480 PNG over
stdout and exits. No network listener, login item or persistent browser is
needed. No account credential or raw source merge is sent. The Pi checks the
PNG framing and dimensions before conversion. An SSH error, timeout or invalid
response falls back to the existing sandboxed Pi renderer with a two-minute
cooldown before the next Mac attempt. Omit the flag to use only local rendering.
The health route's renderer field identifies the producer of the current image.

On the Mac as abie, prepare a new private release inside
`~/.local/share/trmnl-render`. Under it copy these files with relative paths
intact from the matched parent and plugin revisions.

- `boundary-service/{renderer.cjs,mac-frame.cjs,package.json,package-lock.json}`
- `plugins/zmanim/src/full.liquid`
- The Pi's pinned `/var/lib/trmnl-boundary/assets/{plugins.css,plugins.js}`
  into the release's `assets/` directory.

Run `npm ci --omit=dev --ignore-scripts` with a private cache from the new
release's boundary-service directory. Install the matching WebKit with
`PLAYWRIGHT_SKIP_BROWSER_GC=1 node node_modules/playwright-core/cli.js install webkit`.
Verify a fixture over stdin with `/opt/homebrew/bin/node mac-frame.cjs`, then
atomically point `~/.local/share/trmnl-render/current` at the verified release.
Verify the Pi can run the fixed SSH command with strict host checking, inspect
the converted image and preserve the previous target for rollback. Mirror
future template and framework changes on both hosts before enabling offload.

An unchanged frame index stays on disk. Checks run on source changes, at
the preparation threshold, at transitions and at least once per minute.
The 15-minute footer refresh and all original freshness limits still apply.
Failures use bounded backoff. Missing or imminent screens retry within
30 seconds plus one scheduler tick. Source downloads run independently
of the first render from the cached calendar.
