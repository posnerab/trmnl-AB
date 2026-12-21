# Scripts

## Zmanim MCP

Run these commands from trmnl-AB with the sibling shared and smarthome
repositories installed. The helpers use the smarthome Python environment.
The optional name `zmanim` or `trmnl:zmanim` selects the fixed Zmanim target.

```bash
python scripts/test_mcp_connection.py
python scripts/trmnl-helper.py test-mcp zmanim
python scripts/query_plugin_info.py
python scripts/plugin_settings.py
python scripts/trmnl-mcp-keyring.py --check
```

The check reads the live plugin identity. The info command lists the local
tools and settings. The settings command also reads merged variables.
Without `--check` the launcher serves MCP over stdio. Use `--plugin-key`
only to explicitly test or launch the separate hosted MCP with its own
working plugin credential. No secrets go into URLs or arguments.
`trmnl-helper.py list` lists aliases and `get` reports availability only.

## Zmanim transform tester

`zmanim_transform.js` is the canonical transform deployed to TRMNL.
`test_zmanim.js` fetches the matching Hebcal zmanim and calendar responses,
then runs that transform with an injectable clock.

```bash
npm run zmanim
npm run zmanim -- --at 2026-06-07T13:47
npm run zmanim -- --at 2026-06-07T21:00 --json
```
