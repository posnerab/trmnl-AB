import unittest
from unittest.mock import Mock, patch
from fetch_sources import BASE, fetch


class SourceTests(unittest.TestCase):
    def setUp(self):
        self.sleep = self.enterContext(patch('fetch_sources.time.sleep'))
        self.session = Mock()
        self.session.post.return_value.status_code = 202
        self.session.get.return_value.status_code = 200
        self.raw = {'weather_140203': {'temperature': 40}, 'lunar_calendar_141216': {'age': 12},
                    'private_plugin_384908': {'merge_variables': {'aqi': 20}, 'private': True},
                    'trmnl': {'account': True}}
        self.session.get.return_value.json.return_value = {'data': {'transform_raw_input': self.raw}}

    def test_only_display_data(self):
        result = fetch(self.session)
        self.sleep.assert_called_once_with(8)
        self.session.post.assert_called_once_with(BASE + 'refreshes', json={}, timeout=(2, 20), allow_redirects=False)
        self.session.get.assert_called_once_with(BASE + 'merge_variables', timeout=(2, 25), allow_redirects=False)
        self.assertEqual(set(result), set(self.raw) - {'trmnl'})
        self.assertEqual(result['private_plugin_384908'], {'merge_variables': {'aqi': 20}})

    def test_slow_request_leaves_time_for_read(self):
        for elapsed, wait in ((18, 2), (21, 0)):
            self.sleep.reset_mock()
            with patch('fetch_sources.time.monotonic', side_effect=[100, 100 + elapsed]):
                fetch(self.session)
            if wait:
                self.sleep.assert_called_once_with(wait)
            else:
                self.sleep.assert_not_called()

    def test_no_retry_or_redirect(self):
        for code in (302, 401, 503):
            self.session.reset_mock()
            self.session.post.return_value.status_code = code
            with self.assertRaises(ValueError):
                fetch(self.session)
            self.session.post.assert_called_once()
            self.session.get.assert_not_called()
            self.sleep.assert_not_called()

    def test_invalid_read(self):
        self.session.get.return_value.status_code = 401
        with self.assertRaises(ValueError):
            fetch(self.session)
        self.session.get.return_value.status_code = 200
        self.raw['weather_140203'] = {}
        with self.assertRaises(ValueError):
            fetch(self.session)

    def test_lost_response_does_not_replay_a_refresh(self):
        self.session.post.side_effect = TimeoutError()
        with self.assertRaises(TimeoutError):
            fetch(self.session)
        self.session.post.assert_called_once()
        self.session.get.assert_not_called()
