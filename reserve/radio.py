"""Private standby access point. Run as root on the wired Pi only."""
import os
from pathlib import Path
import re
import secrets
import signal
import subprocess as sp
import sys
import time

CONFIG = Path('/etc/trmnl-reserve')
RUN = Path('/run/trmnl-reserve')
NS = 'trmnl-reserve'
INSIDE = ['ip', 'netns', 'exec', NS]
CHANNELS = [str(i) for i in range(2412, 2463, 5)]


def run(*cmd, data=None, seconds=12):
    return sp.run(cmd, input=data, capture_output=True, text=True, errors='replace',
                  check=True, timeout=seconds).stdout


def scan(ssid):
    result = run(*INSIDE, 'iw', 'dev', 'wlan0', 'scan', 'freq', *CHANNELS, 'flush')
    return any(line.strip() == 'SSID: ' + ssid for line in result.splitlines())


def wired():
    if ' dev eth0 ' not in run('ip', '-4', 'route', 'get', '1.1.1.1'):
        return False
    run('curl', '--interface', 'eth0', '-fsS', '--max-time', '7', '-o', '/dev/null',
        'https://trmnl.com/')
    return True


def settings(test):
    ssid = (CONFIG / 'ssid').read_text().strip()
    mac = (CONFIG / 'station').read_text().strip()
    key = (CONFIG / 'psk').read_text().strip()
    if not (re.fullmatch('[ -~]{1,32}', ssid) and re.fullmatch('([0-9a-f]{2}:){5}[0-9a-f]{2}', mac)
            and re.fullmatch('[a-f0-9]{64}', key)):
        raise ValueError('Invalid provisioning')
    if test:
        ssid = 'TRMNL-test-' + secrets.token_hex(4)
        key = secrets.token_hex(32)
    (RUN / 'allowed').write_text(mac + '\n')
    (RUN / 'ap.conf').write_text(f"""interface=wlan0
driver=nl80211
country_code=US
hw_mode=g
channel=6
ssid2={ssid.encode().hex()}
auth_algs=1
wpa=2
wpa_key_mgmt=WPA-PSK
wpa_psk={key}
rsn_pairwise=CCMP
max_num_sta=1
macaddr_acl=1
accept_mac_file={RUN}/allowed
ap_isolate=1
""")
    return ssid, mac


# No forwarding, DHCP, route or firewall edits in the host network namespace.
RULES = """
table inet reserve {
 chain input {
  type filter hook input priority 0; policy drop;
  iifname "lo" accept
  ct state established,related accept
  iifname "wlan0" udp sport 68 udp dport 67 accept
  iifname "wlan0" ip saddr 172.29.64.2 ip daddr 172.29.64.1 meta l4proto { tcp, udp } th dport 53 accept
 }
 chain forward {
  type filter hook forward priority 0; policy drop;
  iifname "tap0" oifname "wlan0" ct state established,related accept
  iifname != "wlan0" drop
  oifname != "tap0" drop
  ip saddr != 172.29.64.2 drop
  ip daddr { 0.0.0.0/8, 10.0.0.0/8, 100.64.0.0/10, 127.0.0.0/8, 169.254.0.0/16, 172.16.0.0/12, 192.168.0.0/16, 224.0.0.0/3 } drop
  meta nfproto ipv4 tcp dport { 80, 443 } accept
  meta nfproto ipv4 udp dport 123 accept
 }
 chain postrouting {
  type nat hook postrouting priority 100;
  oifname "tap0" ip saddr 172.29.64.2 masquerade
 }
}
"""


def require_private_mounts():
    # slirp's sandbox unmounts filesystems. On a shared mount tree those
    # events can propagate back to PID 1. Check the *entire* tree before
    # even creating our local named namespace mount.
    if os.stat('/proc/self/ns/mnt').st_ino == os.stat('/proc/1/ns/mnt').st_ino:
        raise RuntimeError('Need a separate mount namespace')
    if any(x != 'private' for x in run('findmnt', '-rn', '-o', 'PROPAGATION').splitlines()):
        raise RuntimeError('Mount propagation is not private')


def test_path():
    # Bind a synthetic client to a veth in place of the radio after the
    # test beacon. Exercise the real NAT, DNS and forwarding rules.
    peer = NS + '-peer'
    run('ip', 'netns', 'add', peer)
    client = ['ip', 'netns', 'exec', peer]
    try:
        run(*INSIDE, 'ip', 'link', 'add', 'probe', 'type', 'veth', 'peer', 'name', 'client')
        run(*INSIDE, 'ip', 'link', 'set', 'client', 'netns', peer)
        run(*INSIDE, 'ip', 'addr', 'del', '172.29.64.1/30', 'dev', 'wlan0')
        run(*INSIDE, 'ip', 'addr', 'add', '172.29.64.1/30', 'dev', 'probe')
        run(*INSIDE, 'ip', 'link', 'set', 'probe', 'up')
        run(*INSIDE, 'nft', '-f', '-', data='delete table inet reserve\n' + RULES.replace('wlan0', 'probe'))
        run(*client, 'ip', 'addr', 'add', '172.29.64.2/30', 'dev', 'client')
        run(*client, 'ip', 'link', 'set', 'client', 'up')
        run(*client, 'ip', 'route', 'add', 'default', 'via', '172.29.64.1')
        for host, path in [('trmnl.com', '/'), ('zmanim.abie.live','/trmnl/display')]:
            answer = run(*INSIDE,'dig','@10.0.2.3',host,'A','+short','+time=2','+tries=1')
            address = next(x for x in answer.splitlines() if re.fullmatch(r'[0-9.]+',x))
            run(*client, 'curl','-fsS','--max-time','8','--resolve',host+':443:'+address,
                'https://' + host + path,'-o','/dev/null')
            print('Forwarded HTTPS OK:',host,flush=True)
    finally:
        run('ip', 'netns', 'del', peer)


def serve(mac, test):
    children = []
    def start(*args):
        children.append(sp.Popen(args, stdout=sp.DEVNULL, stderr=sp.DEVNULL))

    try:
        # Independent inner mount namespace even if the outer view gains
        # an iproute2 shared netns bind mount.
        start('unshare', '--mount', '--propagation', 'private', 'slirp4netns', '--netns-type=path', '--configure', '--disable-host-loopback',
              '--enable-sandbox', '--enable-seccomp', '/run/netns/' + NS, 'tap0')
        for _ in range(50):
            if 'default via 10.0.2.2' in run(*INSIDE, 'ip', 'route'):
                break
            time.sleep(.1)
        else:
            raise RuntimeError('Uplink failed')
        run(*INSIDE, 'nft', '-f', '-', data=RULES)
        run(*INSIDE, 'sysctl', '-qw', 'net.ipv4.ip_forward=1')
        run(*INSIDE, 'ip', 'addr', 'add', '172.29.64.1/30', 'dev', 'wlan0')
        start(*INSIDE, 'hostapd', str(RUN / 'ap.conf'))
        time.sleep(2)
        if 'type AP' not in run(*INSIDE, 'iw', 'dev', 'wlan0', 'info'):
            raise RuntimeError('AP did not start')
        start(*INSIDE, 'dnsmasq', '-k', '--conf-file=/dev/null', '--bind-interfaces',
              '--interface=wlan0', '--except-interface=lo', '--dhcp-leasefile=/dev/null',
              '--dhcp-range=172.29.64.0,static,255.255.255.252,5m', '--dhcp-host=' + mac + ',172.29.64.2',
              '--no-resolv', '--server=10.0.2.3', '--no-hosts', '--pid-file=')
        time.sleep(1)
        if any(p.poll() is not None for p in children):
            raise RuntimeError('AP process failed')
        if test:
            print('Test radio ready, checking DNS', flush=True)
            if not run(*INSIDE, 'dig', '@172.29.64.1', 'trmnl.com', '+short', '+time=3', '+tries=1').strip():
                raise RuntimeError('No DNS result')
            test_path()
            return
        print('Backup AP ready', flush=True)
        # Return to station mode after a client sleep or a bounded window. The
        # single radio cannot reliably scan other channels during AP operation.
        end = time.monotonic() + 18 * 60
        while time.monotonic() < end:
            if any(p.poll() is not None for p in children):
                raise RuntimeError('AP process stopped')
            if mac in run(*INSIDE, 'iw', 'dev', 'wlan0', 'station', 'dump'):
                print('Display associated', flush=True)
                while time.monotonic() < end and mac in run(*INSIDE, 'iw', 'dev', 'wlan0', 'station', 'dump'):
                    time.sleep(2)
                break
            time.sleep(2)
    finally:
        for p in reversed(children):
            if p.poll() is None:
                p.terminate()
            try:
                p.wait(timeout=3)
            except sp.TimeoutExpired:
                p.kill()
                p.wait()


def missed(count, present):
    return 0 if present else count + 1


def main(test):
    os.umask(0o077)
    require_private_mounts()
    ssid, mac = settings(test)
    if run('nmcli', '-g', 'GENERAL.STATE', 'dev', 'show', 'wlan0').split()[0] not in ('10', '20', '30'):
        raise RuntimeError('Radio in use')
    if run('nmcli', '-g', 'TYPE', 'con', 'show').find('802-11-wireless') >= 0:
        raise RuntimeError('Radio now has saved profiles')
    run('nmcli', 'radio', 'wifi', 'on')
    run('nmcli', 'dev', 'set', 'wlan0', 'managed', 'no')
    run('ip', 'netns', 'add', NS)
    try:
        run('iw', 'phy', 'phy0', 'set', 'netns', 'name', NS)
        run(*INSIDE, 'ip', 'link', 'set', 'wlan0', 'up')
        count = 0
        while True:
            count = missed(count, scan(ssid))
            if count == 0:
                if not (RUN / 'standby').exists():
                    (RUN / 'standby').touch()
                    print('Home 2.4 GHz visible, standby', flush=True)
            else:
                (RUN / 'standby').unlink(missing_ok=True)
            if test or (count >= 3 and wired() and not scan(ssid)):
                serve(mac, test)
                return
            time.sleep(30 if count == 0 else 10)
    finally:
        run('ip', 'netns', 'del', NS)
        (RUN / 'ap.conf').unlink(missing_ok=True)


if __name__ == '__main__':
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    main(sys.argv[1:] == ['--test'])
