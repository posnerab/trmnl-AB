"""Compatibility entry points for the workspace's fixed Zmanim MCP server."""
import argparse
import asyncio
import json
import os
from pathlib import Path
import subprocess
import sys

HOME = Path(__file__).resolve().parents[2] / "smarthome"
PROXY = HOME / "scripts" / "trmnl" / "mcp_proxy.py"
TARGET = "trmnl:zmanim"


def interpreter():
    # Use the environment with the server's MCP SDK, including Windows SSH
    # sessions where the .venv junction may be unavailable.
    for folder in (".venv", ".venv.cpython315"):
        python = HOME / folder / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
        if python.is_file() and PROXY.is_file():
            return str(python)
    raise SystemExit("Install the sibling smarthome MCP environment first.")


async def inspect_plugin(settings):
    from mcp import ClientSession, StdioServerParameters
    from mcp.client.stdio import stdio_client
    params = StdioServerParameters(command=sys.executable, args=["-B", str(PROXY), TARGET],
                                   env=os.environ.copy())
    async with stdio_client(params) as streams:
        async with ClientSession(*streams) as client:
            await client.initialize()
            tools = await client.list_tools()
            result = {"tools": [tool.name for tool in tools.tools]}
            for name in ["IntegrationsShowTool"] + (["MergeVariablesShowTool"] if settings else []):
                reply = await client.call_tool(name, {})
                if reply.isError:
                    raise ValueError("Unconfirmed result")
                data = reply.structuredContent
                if data is None and len(reply.content) == 1 and reply.content[0].type == "text":
                    data = json.loads(reply.content[0].text)
                if not isinstance(data, dict):
                    raise ValueError("Unexpected tool result")
                result[name] = data
            print(json.dumps(result, indent=2))


def run(mode, target=None, hosted=False):
    if target not in (None, "zmanim", TARGET):
        raise SystemExit("Expected the Zmanim target. Account and device keys cannot be used as plugin keys.")
    if mode in ("info", "settings"):
        cmd = [interpreter(), "-B", str(Path(__file__).resolve()), mode]
    else:
        cmd = [interpreter(), "-B", str(PROXY), TARGET]
        if mode == "check":
            cmd.append("--check")
        if hosted:
            cmd.append("--plugin-key")
    raise SystemExit(subprocess.call(cmd))


def main(mode):
    parser = argparse.ArgumentParser(description="TRMNL Zmanim MCP")
    parser.add_argument("credential", nargs="?", help="zmanim or trmnl:zmanim")
    parser.add_argument("--namespace", choices=["trmnl"], default="trmnl")
    if mode == "serve":
        parser.add_argument("--check", action="store_true")
    if mode in ("serve", "check"):
        parser.add_argument("--plugin-key", action="store_true", help="Explicit legacy hosted MCP check or launch")
    args = parser.parse_args()
    run("check" if getattr(args, "check", False) else mode, args.credential, getattr(args, "plugin_key", False))


if __name__ == "__main__":
    if sys.argv[1:] not in (["info"], ["settings"]):
        raise SystemExit("Use query_plugin_info.py or plugin_settings.py")
    try:
        asyncio.run(inspect_plugin(sys.argv[1] == "settings"))
    except Exception:
        raise SystemExit("Zmanim MCP read failed. Inspect the connection with test_mcp_connection.py.") from None
