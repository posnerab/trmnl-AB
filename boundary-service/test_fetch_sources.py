import unittest
from unittest.mock import Mock
from fetch_sources import BASE, fetch


class SourceTests(unittest.TestCase):
    def setUp(self):
        self.session = Mock()
        self.session.post.return_value.status_code = 202
        self.session.get.return_value.status_code = 200
        self.raw = {'weather_140203': {'temperature': 40}, 'lunar_calendar_141216': {'age': 12},
                    'private_plugin_384908': {'merge_variables': {'aqi': 20}, 'private': True},
                    'trmnl': {'account': True}}
        self.session.get.return_value.json.return_value = {'data': {'transform_raw_input': self.raw}}

    def test_only_display_data(self):
        result = fetch(self.session)
        self.session.post.assert_called_once_with(BASE + 'refreshes', json={}, timeout=(2, 20), allow_redirects=False)
        self.session.get.assert_called_once_with(BASE + 'merge_variables', timeout=(2, 25), allow_redirects=False)
        self.assertEqual(set(result), set(self.raw) - {'trmnl'})
        self.assertEqual(result['private_plugin_384908'], {'merge_variables': {'aqi': 20}})

    def test_no_retry_or_redirect(self):
        for code in (302, 401, 503):
            self.session.reset_mock()
            self.session.post.return_value.status_code = code
            with self.assertRaises(ValueError):
                fetch(self.session)
            self.session.post.assert_called_once()
            self.session.get.assert_not_called()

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
