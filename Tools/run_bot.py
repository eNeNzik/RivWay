"""Build and run the same local jobs exposed through the RivWay MCP server."""
import time

from drive100_mcp import invoke


def main():
    for job in ("drive100_build", "drive100_bot"):
        state = invoke(job, {})
        print(job, state["log"], flush=True)
        while state["running"]:
            time.sleep(1)
            state = invoke("drive100_status", {})
        if not state["success"]:
            print(state.get("error") or state.get("test") or state.get("tail"))
            return 1
    print(state["test"])
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
