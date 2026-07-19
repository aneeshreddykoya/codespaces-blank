import os
import ctypes
import sys
from fastapi import FastAPI, WebSocket, WebSocketDisconnect, Request
from fastapi.responses import HTMLResponse
from fastapi.templating import Jinja2Templates
from pydantic import BaseModel

app = FastAPI()
templates = Jinja2Templates(directory="templates")

# Compile check & Shared Object Loading
lib_path = "./libengine.so" if sys.platform != "win32" else "./engine.dll"
if not os.path.exists(lib_path):
    print(f"Error: Compiled binary {lib_path} not found. Please compile engine.cpp first.")
    sys.exit(1)

engine_lib = ctypes.CDLL(lib_path)

# Set argument and return mappings for ctypes
engine_lib.create_engine.restype = ctypes.c_void_p
engine_lib.process_order.argtypes = [ctypes.c_void_p, ctypes.c_uint64, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_bool]
engine_lib.cancel_order.argtypes = [ctypes.c_void_p, ctypes.c_uint64]
engine_lib.get_depth.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint32), ctypes.POINTER(ctypes.c_uint32), ctypes.c_bool, ctypes.c_int]
engine_lib.get_depth.restype = ctypes.c_int

# Instantiate the engine
engine = engine_lib.create_engine()
connected_websockets = set()

class OrderModel(BaseModel):
    id: int
    price: int
    quantity: int
    is_buy: bool

def fetch_order_book_state():
    max_levels = 5
    prices_arr = (ctypes.c_uint32 * max_levels)()
    qtys_arr = (ctypes.c_uint32 * max_levels)()
    
    # Extract Bids
    bid_count = engine_lib.get_depth(engine, prices_arr, qtys_arr, True, max_levels)
    bids = [{"price": prices_arr[i], "quantity": qtys_arr[i]} for i in range(bid_count)]
    
    # Extract Asks
    ask_count = engine_lib.get_depth(engine, prices_arr, qtys_arr, False, max_levels)
    asks = [{"price": prices_arr[i], "quantity": qtys_arr[i]} for i in range(ask_count)]
    
    return {"bids": bids, "asks": asks}

async def broadcast_updates():
    state = fetch_order_book_state()
    for ws in list(connected_websockets):
        try:
            await ws.send_json(state)
        except Exception:
            connected_websockets.remove(ws)
@app.get("/api/book")
async def get_book():
    return fetch_order_book_state()
@app.get("/", response_class=HTMLResponse)
async def get_dashboard(request: Request):
    return templates.TemplateResponse("index.html", {"request": request})

@app.post("/api/order")
async def place_order(order: OrderModel):
    engine_lib.process_order(engine, order.id, order.price, order.quantity, order.is_buy)
    await broadcast_updates()
    return {"status": "success"}

@app.post("/api/cancel/{order_id}")
async def cancel_order(order_id: int):
    engine_lib.cancel_order(engine, order_id)
    await broadcast_updates()
    return {"status": "success"}

@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket):
    await websocket.accept()
    connected_websockets.add(websocket)
    # Send initial snapshot immediately upon connecting
    await websocket.send_json(fetch_order_book_state())
    try:
        while True:
            await websocket.receive_text() # Hold connection open
    except WebSocketDisconnect:
        connected_websockets.remove(websocket)