"""Local stdio MCP for this RivWay checkout. Only fixed Unreal operations."""
import json
import http.client
import socket
import time
import subprocess
import sys
import threading
from uuid import uuid4
from pathlib import Path

root = Path(__file__).resolve().parents[1]
project = root / "RivWay.uproject"
engine = Path.home() / "Epic Games/UE_5.9/Engine"
editor = engine / "Binaries/Win64/UnrealEditor-Cmd.exe"
module = root / "Binaries/Win64/UnrealEditor-RivWay.dll"
dotnet = engine / "Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe"
ubt = engine / "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll"
logs = root / "Saved/RivWayMCP"
shot = root / "Saved/Screenshots/RivWay.png"
tools = {
    "drive100_status": "Inspect RivWay, engine paths, active job and last result. Poll until running is false.",
    "drive100_build": "Start a Development Editor build of RivWay via UnrealBuildTool. Poll drive100_status.",
    "drive100_test": "Run a headless UE game test of driving, camera and HUD. Requires build. Poll drive100_status.",
    "drive100_bot": "Drive the island coast in Unreal headlessly. Poll drive100_status for the result and archived log.",
    "drive100_capture": "Render the starting view in Unreal offscreen to a local PNG. Requires build. Poll drive100_status.",
    "drive100_editor_start": "Start RivWay's own offscreen editor and connect to the built-in Epic MCP. Poll drive100_status. Save changes before stopping or disconnecting.",
    "drive100_editor_stop": "Close only this server's headless editor. Save changes before stopping.",
    "drive100_editor_request": "Use Unreal Engine's native MCP after editor_start. Start with schemas to inspect supported operations. Save edits explicitly. Only perform requested operations.",
}
native_ops = ["list_toolsets","describe_toolsets","describe_tools","call_tool"]
query_schema = {"type":"object","required":["operation"],"additionalProperties":False,
                "properties":{"operation":{"type":"string","enum":["schemas",*native_ops]},
                              "arguments":{"type":"object","additionalProperties":True}}}
lock = threading.RLock()
job = {"running": False}

class Epic:
    process = None
    ready = False
    session = None
    serial = 0

    def alive(self):
        return self.process is not None and self.process.poll() is None

    def post(self, method, params):
        self.serial += 1
        msg = {"jsonrpc":"2.0","method":method,"params":params}
        if not method.startswith("notifications/"):
            msg["id"] = self.serial
        headers = {"Content-Type":"application/json","Accept":"application/json, text/event-stream"}
        if self.session:
            headers["Mcp-Session-Id"] = self.session
            headers["MCP-Protocol-Version"] = self.version
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=45)
        try:
            conn.request("POST","/mcp",json.dumps(msg),headers)
            response = conn.getresponse()
            self.session = response.getheader("Mcp-Session-Id", self.session)
            body = response.read().decode("utf-8")
            if response.status >= 300:
                raise ValueError(f"Epic MCP HTTP {response.status}: {body[:400]}")
            if "id" not in msg:
                return
            if "text/event-stream" in response.getheader("Content-Type",""):
                body = next((line[5:] for line in body.splitlines() if line.startswith("data:") and '"id"' in line),"{}")
            data = json.loads(body)
            if "result" not in data:
                raise ValueError(str(data.get("error","No native MCP response"))[:500])
            return data["result"]
        finally:
            conn.close()

    def start(self, log):
        self.session = None
        self.ready = False
        with socket.socket() as s:
            s.bind(("127.0.0.1",0))
            self.port = s.getsockname()[1]
        self.stop_path = logs / f"stop-{self.port}"
        self.stop_path.unlink(missing_ok=True)
        args = [editor,project,"-RivWayBridge","-ModelContextProtocolStartServer",
                f"-ModelContextProtocolPort={self.port}","-RenderOffscreen","-unattended",
                "-NoSound","-NoSplash","-NoLiveCoding","-NoP4","-NoRestoreOpenAssets",
                "-stdout","-FullStdOutLogOutput","-ExecCmds=t.MaxFPS 20"]
        with log.open("wb") as stream:
            self.process = subprocess.Popen(args,cwd=root,stdin=subprocess.DEVNULL,stdout=stream,
                stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            for _ in range(600):
                if not self.alive():
                    raise ValueError("UE process exited. Inspect editor_start log.")
                boot = log.read_text(errors="replace")
                if f"Starting MCP server on port {self.port} " in boot and "Engine is initialized." in boot:
                    break
                time.sleep(1)
            else:
                raise ValueError("UE startup timed out")
            init = self.post("initialize",{"protocolVersion":"2025-06-18","capabilities":{},
                "clientInfo":{"name":"RivWay","version":"1.0"}})
            self.version = init["protocolVersion"]
            self.post("notifications/initialized",{})
            self.schemas = self.post("tools/list",{})["tools"]
            for _ in range(150):
                probe = self.post("tools/call",{"name":"list_toolsets","arguments":{}})
                if not probe.get("isError"):
                    break
                if "slow task" not in str(probe).lower():
                    raise ValueError(str(probe)[:500])
                time.sleep(2)
            else:
                raise ValueError("Unreal is still busy with startup tasks")
            self.ready = True
            return {"success":True,"native":init["serverInfo"],"tools":[t["name"] for t in self.schemas]}
        except Exception:
            self.stop()
            raise

    def stop(self):
        self.ready = False
        if self.alive():
            self.stop_path.touch()
            self.process.wait(timeout=90)
            self.stop_path.unlink(missing_ok=True)
        return {"success":True}

    def request(self,args):
        if not self.ready or not self.alive():
            raise ValueError("Start the RivWay editor first.")
        op = args.get("operation")
        if op == "schemas":
            return {"content":[{"type":"text","text":json.dumps(self.schemas)}]}
        if op not in native_ops or not isinstance(args.get("arguments",{}),dict):
            raise ValueError("Unsupported native request.")
        return self.post("tools/call",{"name":op,"arguments":args.get("arguments",{})})

epic = Epic()

def tail(path, size=1800):
    if not path.is_file():
        return ""
    with path.open("rb") as f:
        f.seek(max(0, path.stat().st_size-size))
        return f.read().decode("utf-8", "replace").strip()

def status():
    with lock:
        result = dict(job)
    if "log" in result:
        result["tail"] = tail(Path(result["log"]))
    missing = [str(p) for p in (project, editor, dotnet, ubt, engine/"Source/UnrealEditor.Target.cs") if not p.is_file()]
    return {"project": str(project), "engine": str(engine), "missing": missing, "editor_connected":epic.ready and epic.alive(),
            "module_exists": module.is_file(), **result}

def worker(name, log):
    if name in ("drive100_editor_start","drive100_editor_stop"):
        try:
            info = epic.start(log) if name.endswith("_start") else epic.stop()
        except Exception as exc:
            info = {"success":False,"error":str(exc)}
        with lock:
            job.update(info, running=False)
        return
    try:
        if name == "drive100_build":
            cmd = [dotnet, ubt, "RivWayEditor", "Win64", "Development", f"-Project={project}",
                   "-WaitMutex", "-NoHotReloadFromIDE", "-NoUBA", "-MaxParallelActions=4"]
        else:
            cmd = [editor, project, "-game", "-unattended", "-NoSplash", "-NoSound",
                   "-NoLiveCoding", "-NoP4", "-stdout", "-FullStdOutLogOutput", "-NoScreenMessages"]
            if name in ("drive100_test", "drive100_bot"):
                mode = "-RivWayBot" if name == "drive100_bot" else "-RivWayTest"
                cmd += ["-NullRHI", mode, "-NoShaderCompile"]
            else:
                cmd += ["-RenderOffscreen", "-RivWayCapture", "-ResX=1280", "-ResY=720",
                        "-windowed", "-ForceRes", "-NoVSync"]
        before = shot.stat().st_mtime_ns if shot.is_file() else 0
        with log.open("wb") as stream:
            result = subprocess.run(cmd, cwd=root, stdin=subprocess.DEVNULL, stdout=stream,
                                    stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW,
                                    timeout=300 if name == "drive100_bot" else 1500, check=False)
        ok = result.returncode == 0
        info = {"exit_code": result.returncode}
        if name == "drive100_build":
            ok = ok and module.is_file()
        elif name == "drive100_bot":
            markers = [line.strip() for line in log.read_text(errors="replace").splitlines()
                       if "LogRivWayBot:" in line and "RivWay bot " in line]
            info["test"] = markers[-1] if markers else "No bot result"
            ok = ok and "RivWay bot PASS" in info["test"]
        elif name == "drive100_test":
            markers = [s.strip() for s in log.read_text(errors="replace").splitlines()
                       if "RivWay engine test " in s]
            info["test"] = markers[-1] if markers else "no result"
            ok = ok and "RivWay engine test PASS" in info["test"]
        else:
            ok = ok and shot.is_file() and shot.stat().st_mtime_ns > before and shot.stat().st_size > 0
            if ok:
                info["png"] = str(shot)
        info["success"] = ok
    except Exception as exc:
        info = {"success": False, "error": str(exc)}
    with lock:
        job.update(info, running=False)

def invoke(name, args):
    if name not in tools or args != {}:
        raise ValueError("Only listed RivWay tools with empty arguments are accepted.")
    with lock:
        state = status()
        if name == "drive100_status":
            return state
        if state["running"]:
            raise ValueError("A job is running. Poll drive100_status.")
        if epic.alive() and name != "drive100_editor_stop":
            raise ValueError("Save edits and stop the running editor first.")
        if state["missing"] or (name != "drive100_build" and not state["module_exists"]):
            raise ValueError("Check engine installation and build RivWay first. " + str(state["missing"]))
        logs.mkdir(parents=True, exist_ok=True)
        log = logs / (name + ".log")
        if name == "drive100_bot":
            folder = logs / "BotRuns"
            folder.mkdir(exist_ok=True)
            log = folder / f"{time.strftime('%Y%m%d-%H%M%S')}-{uuid4().hex[:8]}.log"
        job.clear()
        job.update(name=name, log=str(log), running=True)
        threading.Thread(target=worker, args=(name, log), daemon=False).start()
        return dict(job)

def dispatch(req):
    method = req.get("method")
    if method == "initialize":
        version = req.get("params", {}).get("protocolVersion")
        return {"protocolVersion": version if version in ("2024-11-05","2025-03-26","2025-06-18","2025-11-25") else "2025-11-25",
                "serverInfo":{"name":"drive100","version":"1.0.0"}, "capabilities":{"tools":{}}}
    if method == "ping":
        return {}
    if method == "tools/list":
        return {"tools":[{"name":name,"description":desc,
                          "inputSchema":query_schema if name=="drive100_editor_request" else {"type":"object","properties":{},"additionalProperties":False},
                          "annotations":{"readOnlyHint":name=="drive100_status","openWorldHint":False}}
                         for name,desc in tools.items()]}
    if method == "tools/call":
        params = req["params"]
        try:
            if params["name"]=="drive100_editor_request":
                return epic.request(params.get("arguments",{}))
            data = invoke(params["name"], params.get("arguments", {}))
            return {"content":[{"type":"text","text":json.dumps(data, ensure_ascii=False)}]}
        except (OSError, ValueError, http.client.HTTPException) as exc:
            return {"isError":True,"content":[{"type":"text","text":str(exc)}]}
    raise LookupError("Method not found")

def serve():
    for line in sys.stdin.buffer:
        response = {"jsonrpc":"2.0","id":None}
        try:
            req = json.loads(line)
            if "id" not in req:
                continue
            response["id"] = req["id"]
            response["result"] = dispatch(req)
        except (KeyError, TypeError, ValueError, AttributeError) as exc:
            response["error"] = {"code":-32602,"message":str(exc)}
        except LookupError:
            response["error"] = {"code":-32601,"message":"Method not found"}
        print(json.dumps(response), flush=True)

if __name__ == "__main__":
    try:
        serve()
    finally:
        for thread in threading.enumerate():
            if thread is not threading.current_thread() and not thread.daemon:
                thread.join()
        epic.stop()
