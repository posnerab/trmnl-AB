# TRMNL during outages

## Standby radio on Homebridge

This is for a failed 2.4 GHz access point with working Ethernet and internet.
The stock OG+ can join the Pi with its existing WPA2 settings. No pairing,
playlist, DNS, DHCP or router change is required. Standby scans channels
1–11 every 30 seconds. After three misses spaced ten seconds apart, it
checks the wired default route, reaches TRMNL over HTTPS and scans once
more before beaconing. A visible but broken AP will not trigger takeover.
The display still has to wake and connect. Control returns to scanning
when the station disconnects or after 18 minutes. The Pi may therefore
continue beaconing briefly after recovery. During a real outage other
devices may see the network, but only the pinned station can join.

The service owns only the previously unused wlan0. The AP, single static
DHCP lease, DNS proxy and nft rules stay inside a network namespace.
The uplink uses slirp4netns. Forwarded traffic is IPv4 web and NTP only,
with private destinations blocked. Host forwarding stays off.
No second DHCP server may be bound to the home LAN.

On the Pi, install Debian hostapd, dnsmasq-base, iw, nftables,
slirp4netns, curl and dnsutils. Leave the distribution hostapd unit
masked. Provision root-only /etc/trmnl-reserve (0700) with three 0600
files, ssid (exact home network), station (verified lowercase colon MAC)
and psk (64 hex WPA2 derived key for that SSID, treat as a password).
Never record these values in logs or arguments. Recheck provisioning
after any Wi-Fi change. Never leave other saved NetworkManager Wi-Fi
profiles on this dedicated radio.

Always use the unit's private mount wrapper, even in tests. A privileged
slirp sandbox launched on a shared mount tree can unmount host filesystems.
The initial Pi trial caused a temporary loss of system mounts and delayed
logins. The service requires a private tree before starting and wraps
slirp in another private mount namespace. Keep both protections.

From a clean main checkout run the tests below. Back up any prior service
and script, install radio.py under /usr/local/lib/trmnl-reserve and the
service in /etc/systemd/system as root-owned files. Verify the unit with
systemd-analyze, reload systemd and enable --now trmnl-reserve.service.
Verify standby in the journal and /run/trmnl-reserve/standby, absence of
a hostapd process, wired routing, and a normal display check-in.

With the standby service stopped, the following transient check uses a
random network and random key. It runs DNS and exercises both HTTPS
destinations over a simulated client, without disconnecting the home AP.
Compare host mounts and verify a new service and SSH session afterward.
Only a real outage can confirm the panel joins and downloads its screen.

```sh
sudo -n systemd-run --wait --collect -p PrivateMounts=yes \
  -p RuntimeDirectory=trmnl-reserve -p RuntimeDirectoryMode=0700 \
  -p KillMode=mixed -p RuntimeMaxSec=65 -p LimitCORE=0 \
  /usr/bin/unshare --mount --propagation private /usr/bin/python3 -I \
  /usr/local/lib/trmnl-reserve/radio.py --test
```

A second check runs alongside standby. It uses virtual interfaces only,
a synthetic DHCP client and the installed radio firewall. It verifies the
current PNG dimensions, bit depth and digest. Install check_forwarding.py
in the same root-owned directory as radio.py before use.

```sh
sudo -n systemd-run --pipe --wait --collect -p PrivateMounts=yes \
  -p KillMode=mixed -p RuntimeMaxSec=65 -p LimitCORE=0 \
  /usr/bin/unshare --mount --propagation private /usr/bin/python3 -IB \
  /usr/local/lib/trmnl-reserve/check_forwarding.py
```

To roll back, disable --now trmnl-reserve.service. Confirm the radio has
returned to the host, set wlan0 managed yes and restore the previously
disabled Wi-Fi radio with nmcli radio wifi off. Leave Ethernet connected.

## Zero connectivity on the OG+

The private ESP32-C3 build uses the stock OG v1.8.23 wake cycle. It falls
back on timer-wake Wi-Fi or transport failures, with no new server, flash
partition, credential or network request. The embedded schedule uses the
same Milwaukee transform as Redirect at build time. It can only include
CBJ events already published then. Refresh the image for later calendar
revisions and before the exclusive UTC end. Live screens take
precedence and restore the weather, AQI, clothing and live lunar tiles. Manual wakes
and setup, battery and reset handling remain stock.

The offline frame uses the live Milwaukee selection, civil and Hebrew dates,
next zman and up to five following times. When only the final zman remains,
the right column previews tomorrow morning. On Friday before sunset, the second clock is for candle lighting, with
upcoming times in a strip below the reading. The candle clock fills the row
when it becomes the next zman and loses its highlight after it passes.
Other days use the two-candle icon and time beside the weekly notes.
The weekly section includes the
English and Hebrew reading, candle lighting, Shabbos notes and Hebcal events.
The bottom strip pairs published CBJ times with a moon graphic and illuminated
percentage. Six-hour Astronomy Engine phase angles are interpolated across
the 360-degree wrap on the board. Weather and network status are omitted.
When CBJ dates run out, the lower strip switches to calendar information.
The January–February 2027 schedule ends February 28. A new USB build is
needed for subsequent CBJ editions. The online calendar updates independently.

The clock survives ordinary deep
sleep. Offline time is approximate and may drift. After 72 hours since
the last successful clock sync the firmware withdraws cached times.
A power cycle needs a new clock sync. Wake delay is bounded to 60–900
seconds, shortened near transitions. Network retries take additional time.
The panel cannot update without battery power.

From trmnl-AB, use an isolated PlatformIO environment with the official
[GPLv3 sources](https://github.com/usetrmnl/trmnl-firmware/tree/v1.8.23).
Use a fresh, disposable firmware checkout outside the repository. On Apple
Silicon the PlatformIO package may contain x86-only GCC. The matching
native RISC-V compiler download and SHA-256 are in ESP-IDF tools/tools.json
under macos-arm64. Do not change compiler versions.

```sh
npm test
python3 -B -m unittest discover -s boundary-service
python3 -B -m unittest discover -s reserve
git clone -b v1.8.23 --depth 1 https://github.com/usetrmnl/trmnl-firmware.git "$work/fw"
node reserve/calendar.cjs 2026-12-30 2028-01-01 "$work/fw/include/almanac.h"
# In a private environment with Pillow 13.0.0 and astronomy-engine 2.1.19.
# Use local Arial Regular, Arial Bold and Arial Bold for Hebrew.
python3 reserve/art.py "$work/fw/include/almanac.h" "$regular" "$bold" "$hebrew" "$work/fw/include/art.h"
python3 reserve/prepare.py "$work/fw"
python3 reserve/check_wake.py "$work/fw"
(cd "$work/fw" && pio run -e trmnl -j 2)
```

The host test draws every interval with bounds assertions. For a visual check,
compile test_wake.cpp with the same mock headers and pass a UTC epoch second.
Its stdout is an 800 by 480 grayscale frame, one byte per pixel.
Keep firmware, font data, compiled calendar, backups and device receipts private.
The build is not installed by generating it. Use a data cable and verify
the ESP32-C3 and exact station MAC, existing partition map, active slot
and backup before writing. Preserve NVS and pairing. Never write a merged
image over a provisioned board. Check automatic vendor updates before
installation because a future stock update can replace the customization.
Verify a normal check-in, a timed offline transition and return to live
content on the actual panel. Restore the backed-up firmware to roll back.
