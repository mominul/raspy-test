import atexit
from pathlib import Path

from fastapi import FastAPI, Request
from fastapi.responses import HTMLResponse, JSONResponse
from fastapi.staticfiles import StaticFiles
from fastapi.templating import Jinja2Templates

from serial_bridge import DisplayBridge
from config import SERIAL_PORT, SERIAL_BAUD, WEB_HOST, WEB_PORT

app = FastAPI()
bridge = DisplayBridge(SERIAL_PORT, SERIAL_BAUD)

BASE_DIR = Path(__file__).resolve().parent
app.mount("/static", StaticFiles(directory=BASE_DIR / "static"), name="static")
templates = Jinja2Templates(directory=BASE_DIR / "templates")


@app.on_event("startup")
def startup():
    try:
        bridge.connect()
    except Exception as e:
        print(f"Serial connect failed: {e}")


@app.on_event("shutdown")
def shutdown():
    bridge.disconnect()


def ok(data=None):
    return JSONResponse({"ok": True, "data": data})


def err(msg):
    return JSONResponse({"ok": False, "error": msg}, status_code=400)


def serial_call(fn, *args, **kwargs):
    if not bridge.connected:
        return err("not connected")
    try:
        resp = fn(*args, **kwargs)
        if resp and resp.startswith("ERR"):
            return err(resp)
        return ok(resp)
    except Exception as e:
        return err(str(e))


@app.get("/", response_class=HTMLResponse)
def index(request: Request):
    return templates.TemplateResponse("index.html", {"request": request})


@app.get("/api/state")
def api_state():
    if not bridge.connected:
        return err("not connected")
    try:
        state = bridge.query_state()
        if state is None:
            return err("no response")
        return ok(state)
    except Exception as e:
        return err(str(e))


@app.get("/api/ping")
def api_ping():
    if not bridge.connected:
        return err("not connected")
    try:
        return ok(bridge.ping())
    except Exception as e:
        return err(str(e))


@app.post("/api/timer/{action}")
async def api_timer(action: str, request: Request):
    body = await request.json() if action in ("start", "stop", "reset", "set") else {}
    group = body.get("group", "*")

    if action == "start":
        return serial_call(bridge.timer_start, group)
    elif action == "stop":
        return serial_call(bridge.timer_stop, group)
    elif action == "reset":
        return serial_call(bridge.timer_reset, group)
    elif action == "set":
        seconds = body.get("seconds", 0)
        return serial_call(bridge.timer_set, group, seconds)
    return err("unknown action")


@app.post("/api/mark/{action}")
async def api_mark(action: str, request: Request):
    body = await request.json()
    group = body.get("group", "*")

    if action == "set":
        return serial_call(bridge.mark_set, group, body.get("value", 10))
    elif action == "interval":
        return serial_call(bridge.mark_interval, group, body.get("ms", 3000))
    elif action == "start":
        return serial_call(bridge.mark_start, group)
    elif action == "stop":
        return serial_call(bridge.mark_stop, group)
    elif action == "reset":
        return serial_call(bridge.mark_reset, group, body.get("value", 10))
    return err("unknown action")


@app.post("/api/title")
async def api_title(request: Request):
    body = await request.json()
    text = body.get("text", "")
    return serial_call(bridge.set_title, text)


@app.post("/api/brightness")
async def api_brightness(request: Request):
    body = await request.json()
    value = body.get("value", 255)
    return serial_call(bridge.set_brightness, value)


@app.post("/api/clear")
def api_clear():
    return serial_call(bridge.clear)


if __name__ == "__main__":
    import uvicorn
    uvicorn.run(app, host=WEB_HOST, port=WEB_PORT)
