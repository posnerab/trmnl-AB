"""Run as a transient unit with private mounts. Only virtual network devices."""
import hashlib
import ipaddress
import json
import re
import subprocess
import sys
import time

sys.path.insert(0, '/usr/local/lib/trmnl-reserve')
import radio

ns = 'reserve-lab'
peer = ns + '-peer'
ap = ['ip', 'netns', 'exec', ns]
client = ['ip', 'netns', 'exec', peer]
run = radio.run
mac = '02:10:11:12:13:14'


def fetch(host, path):
    answer = run(*client,'dig','@172.29.64.1',host,'A','+short','+time=3','+tries=1')
    addr = next(ipaddress.IPv4Address(x) for x in answer.splitlines() if re.fullmatch('[0-9.]+', x))
    return subprocess.check_output([*client,'curl','-fsS','--max-time','10','--resolve',
                                    f'{host}:443:{addr}','https://'+host+path], timeout=12)


def check():
    run(*ap,'ip','link','add','wlan0','type','veth','peer','name','client')
    run(*ap,'ip','link','set','client','netns',peer)
    run(*ap,'ip','addr','add','172.29.64.1/30','dev','wlan0')
    run(*ap,'ip','link','set','wlan0','up')
    run(*client,'ip','link','set','client','address',mac)
    run(*client,'ip','link','set','client','up')
    # Reuse production DHCP, DNS and slirp arguments without a physical radio.
    processes = []
    def start(*args):
        p = subprocess.Popen(args)
        processes.append(p)
        return p
    try:
        start('unshare','--mount','--propagation','private','slirp4netns','--netns-type=path',
              '--configure','--disable-host-loopback','--enable-sandbox','--enable-seccomp',
              '/run/netns/'+ns,'tap0')
        time.sleep(1)
        run(*ap,'nft','-f','-',data=radio.RULES)
        run(*ap,'sysctl','-qw','net.ipv4.ip_forward=1')
        start(*ap,'dnsmasq','-k','--conf-file=/dev/null','--bind-interfaces','--interface=wlan0',
              '--except-interface=lo','--dhcp-leasefile=/dev/null',
              '--dhcp-range=172.29.64.0,static,255.255.255.252,5m','--dhcp-host='+mac+',172.29.64.2',
              '--no-resolv','--server=10.0.2.3','--no-hosts','--pid-file=')
        time.sleep(1)
        # Do not run any DHCP hook that changes the host resolver.
        run(*client,'busybox','udhcpc','-i','client','-n','-q','-s','/bin/true','-t','3','-T','2')
        print('DHCP lease accepted',flush=True)
        run(*client,'ip','addr','add','172.29.64.2/30','dev','client')
        run(*client,'ip','route','add','default','via','172.29.64.1')
        fetch('trmnl.com','/')
        host='zmanim.abie.live'
        info=json.loads(fetch(host,'/trmnl/display'))
        path='/trmnl/images/'+info['filename']+'.png'
        if not re.fullmatch('/trmnl/images/[0-9a-f]{64}\\.png',path) or info['url']!='https://'+host+path:
            raise ValueError('Unexpected image URL')
        png=fetch(host,path)
        if hashlib.sha256(png).hexdigest()!=info['filename'] or png[16:25].hex()!='00000320000001e001':
            raise ValueError('Invalid image')
        print('DNS, HTTPS, 800x480 1-bit PNG and digest passed',len(png),flush=True)
    finally:
        for p in reversed(processes):
            p.terminate()
            p.wait(timeout=4)


if __name__ == '__main__':
    radio.require_private_mounts()
    created=[]
    try:
        for name in [ns,peer]:
            run('ip','netns','add',name)
            created.append(name)
        check()
    finally:
        for name in reversed(created):
            run('ip','netns','del',name)
