#!/usr/bin/env python3
"""Refresh and read Zmanim inputs with one account API connection."""
import json
import os
import sys
import time

BASE = 'https://trmnl.com/api/plugin_settings/140532/'


def fetch(session):
    # Never replay an uncertain submission. A failed refresh must not be
    # reported as healthy just because an old merge can still be read.
    # Requests gives every resolved address its own connect timeout. Keep
    # unreachable addresses from consuming the helper's entire 55s lifetime.
    # Never retry a POST that may already have reached the server.
    started = time.monotonic()
    response = session.post(BASE + 'refreshes', json={}, timeout=(2, 20), allow_redirects=False)
    if not 200 <= response.status_code < 300:
        raise ValueError('Refresh unavailable')
    # The accepted job publishes the merge asynchronously. Give it a head
    # start without another API call or delaying a slow request past budget.
    remaining = 20 - (time.monotonic() - started)
    if remaining > 0:
        time.sleep(min(8, remaining))
    response = session.get(BASE + 'merge_variables', timeout=(2, 25), allow_redirects=False)
    if response.status_code != 200:
        raise ValueError('Read unavailable')
    raw = response.json()['data']['transform_raw_input']
    # Reject partial merges instead of silently retaining a stale component.
    weather = raw['weather_140203']
    lunar = raw['lunar_calendar_141216']
    aqi = raw['private_plugin_384908']['merge_variables']
    if not all(isinstance(value, dict) and value for value in (weather, lunar, aqi)):
        raise ValueError('Incomplete merge')
    return {'weather_140203': weather, 'lunar_calendar_141216': lunar,
            'private_plugin_384908': {'merge_variables': aqi}}


if __name__ == '__main__':
    import requests
    from shared_credentials import get_credential
    try:
        with requests.Session() as session:
            token = get_credential(os.environ['TRMNL_REFRESH_ALIAS'])
            session.headers.update({'Authorization': 'Bearer ' + token})
            print(json.dumps(fetch(session)))
    except Exception:
        print('TRMNL source update unavailable', file=sys.stderr)
        sys.exit(1)
