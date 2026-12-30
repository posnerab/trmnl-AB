import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path

import radio


class StandbyTests(unittest.TestCase):
    def test_private_mounts_required(self):
        with patch('radio.os.stat') as stat, patch('radio.run') as run:
            stat.return_value.st_ino = 1
            with self.assertRaises(RuntimeError):
                radio.require_private_mounts()
            stat.side_effect = [type('f', (), {'st_ino': x}) for x in (2, 1)]
            run.return_value = 'private\nshared\n'
            with self.assertRaises(RuntimeError):
                radio.require_private_mounts()

    def test_scan_is_exact(self):
        with patch('radio.run', return_value='\tSSID: Home 2\n\tSSID: test\n'):
            self.assertFalse(radio.scan('Home'))
            self.assertTrue(radio.scan('test'))

    def test_false_alarm(self):
        n = 0
        for present in [False, False, True, False]:
            n = radio.missed(n, present)
        self.assertEqual(n, 1)

    def test_configuration(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(radio, 'CONFIG', Path(temp)), \
                patch.object(radio, 'RUN', Path(temp)):
            (radio.CONFIG/'ssid').write_text('Office')
            (radio.CONFIG/'station').write_text('02:10:11:12:13:14')
            (radio.CONFIG/'psk').write_text('0'*64)
            radio.settings(False)
            config = (radio.RUN/'ap.conf').read_text()
            for entry in ['macaddr_acl=1','max_num_sta=1','wpa=2','rsn_pairwise=CCMP']:
                self.assertIn(entry, config.splitlines())
            self.assertNotEqual(radio.settings(True)[0], 'Office')
            self.assertNotIn('0'*64,(radio.RUN/'ap.conf').read_text())
            (radio.CONFIG/'station').write_text('02:10:11:12:13:14\nmacaddr_acl=0')
            with self.assertRaises(ValueError):
                radio.settings(False)

    def test_backup_activation_and_recovery(self):
        for scans, online, expected in [
            ([False]*4, True, True), ([True]*4, True, False),
            ([False]*4, False, False), ([False]*3+[True], True, False),
        ]:
            with tempfile.TemporaryDirectory() as temp, patch.object(radio,'RUN',Path(temp)), \
                    patch('radio.settings',return_value=('Home','mac')), patch('radio.require_private_mounts'), \
                    patch('radio.run', return_value='30 (disconnected)'), patch('radio.time.sleep'), \
                    patch('radio.scan',side_effect=scans), patch('radio.wired',return_value=online), \
                    patch('radio.serve') as serve:
                try:
                    radio.main(False)
                except StopIteration:
                    pass
                self.assertEqual(serve.called,expected)
