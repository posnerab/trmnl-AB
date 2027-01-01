# ab-trmnl

Shared development repo for TRMNL e-ink display projects.

## Notes

Deployment secrets, generated Python bytecode, and machine-specific editor files are intentionally excluded.

## Scripts

Helper scripts are in the `scripts/` directory:

- `trmnl-helper.py` - General utility for credentials and MCP operations
- `test_mcp_connection.py` - Detailed MCP connection testing

See [scripts/README.md](scripts/README.md) for usage.

## Zmanim Time-Travel Tester

The canonical TRMNL transform lives at `scripts/zmanim_transform.js`. Test it
against live Hebcal data for the current time:

```bash
npm run zmanim
```

Test any Milwaukee date and time:

```bash
npm run zmanim -- --at 2026-06-07T13:47
npm run zmanim -- --at 2026-12-04T16:00
```

### Boundary and layout tests

Install the pinned renderer dependencies for the Liquid layout tests first.

```bash
npm ci --prefix boundary-service --ignore-scripts
npm test
```

CBJ Mincha and candle-lighting constants in the Zmanim transform are generated
from the sibling `shared/cbj_calendar/schedule.json`. Update that canonical
calendar and run `shared/scripts/cbj_calendar.py sync`; do not hand-edit the
generated CBJ blocks in either transform copy. Those blocks also carry published
Maariv and special events. The transform follows NextZman's selection and labels;
see [the plugin's parity notes](plugins/zmanim/README.md#nextzman-parity).

## MCP and Credentials

The workspace MCP registry configures `trmnl_zmanim`. Its local server accepts only
the `trmnl:zmanim` target and reads `trmnl:boundary_api` for the fixed Zmanim
API path. The separate hosted plugin key is only used with `--plugin-key`. See the
[workspace MCP guide](../MCP.md) for setup and verification.

A shared credential manager is linked into this repo at `credential_manager.py`.
The actual source lives outside this repo so it can be reused across projects.

Features:

- **Menu-driven interface** - Run `./credential_manager.py` or `python credential_manager.py`
- **Single-line secret entry** - Paste a key and press Enter to save it
- **Escape at any prompt** - Press `Ctrl+C` to cancel and return to menu
- **View stored credentials** - The main menu shows currently stored credentials
- **Namespace support** - Organize credentials by namespace, such as `trmnl:zmanim`

Menu options:

1. Set a credential - Save a new credential with optional context
2. Get a credential - Retrieve a stored credential value
3. Delete a credential - Remove a credential with confirmation
4. Exit

Install dependencies with:

```bash
pip install -r /home/xander/projects/shared/requirements.txt
```

Or use the shared virtual environment:

```bash
source /home/xander/projects/shared/.venv/bin/activate
```

The shared credential toolkit lives at:

- `/home/xander/projects/shared`

This repo can link to it with:

```bash
ln -s /home/xander/projects/shared/credential_manager.py credential_manager.py
```

The TRMNL helper scripts import the shared package from `/home/xander/projects/shared`
directly, so a repo-local `shared_credentials` symlink is no longer required.

For non-interactive unlocks, set:

```bash
export SHARED_CREDENTIALS_MASTER_PASSWORD='your-keyring-password'
```

Typical local setup:

```bash
source ~/.shared-credentials.env
```

## Transition-aligned device refresh

The Pi [boundary service](boundary-service/README.md) reuses the canonical
transform and full Liquid layout, pre-renders upcoming transitions and supplies
TRMNL Redirect with a variable sleep interval. Its deployment and activation
checks are separate from the hosted Plugin Merge configuration.

## Wi-Fi and internet outages

See [standby radio and offline OG+ firmware](reserve/README.md) for the
wired Pi fallback, private calendar build, activation tests and rollback.
