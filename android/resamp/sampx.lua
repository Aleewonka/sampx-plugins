local ffi = require("ffi")
ffi.cdef[[
int sampx_resa_init(const char* dataDir, const char* configPath);
void sampx_resa_state(int connected, int localId);
void sampx_resa_vehicles(int count, const int* ids, const int* handles, const uint64_t* ptrs);
void sampx_resa_peds(int count, const int* ids, const int* handles, const uint64_t* ptrs);
int sampx_resa_chat(const char* text);
int sampx_resa_outgoing(char* buf, int size);
void sampx_resa_tick(void);
]]

local PKG = "com.alyn.resamp"
local DATA = "/sdcard/Android/data/" .. PKG .. "/files"
local LOADER = DATA .. "/mods/AL Loader"
local SRC = LOADER .. "/lib/libsampx_resamp.so"
local DST = "/data/data/" .. PKG .. "/files/libsampx_resamp.so"
local CONFIG = LOADER .. "/sampx.ini"

local RPC_CLIENT_MESSAGE = 93
local GAMESTATE_CONNECTED = 3

local lib = nil

local function copyFile(from, to)
  local i = io.open(from, "rb"); if not i then return false end
  local data = i:read("*a"); i:close()
  local o = io.open(to .. ".tmp", "wb"); if not o then return false end
  o:write(data); o:close()
  return os.rename(to .. ".tmp", to) and true or false
end

local function filterChat(text)
  return lib ~= nil and type(text) == "string" and text:find("#SX:", 1, true) ~= nil
    and lib.sampx_resa_chat(text) ~= 0
end

local function hookChat()
  local ok, sampev = pcall(require, "samp.events")
  if ok and type(sampev) == "table" then
    local prev = sampev.onServerMessage
    sampev.onServerMessage = function(color, text)
      if filterChat(text) then return false end
      if prev then return prev(color, text) end
    end
    return "samp.events"
  end
  if raknetBitStreamReadInt32 and raknetBitStreamReadString then
    local function onRpc(id, bs)
      if id ~= RPC_CLIENT_MESSAGE then return end
      raknetBitStreamReadInt32(bs)
      local len = raknetBitStreamReadInt32(bs)
      local text = (len and len > 0 and len < 4096) and raknetBitStreamReadString(bs, len) or nil
      if raknetBitStreamResetReadPointer then raknetBitStreamResetReadPointer(bs) end
      if filterChat(text) then return false end
    end
    if addEventHandler then addEventHandler("onReceiveRpc", onRpc) else onReceiveRpc = onRpc end
    return "onReceiveRpc"
  end
  return nil
end

local function sampConnected()
  if sampGetGamestate then return sampGetGamestate() == GAMESTATE_CONNECTED end
  local ip = sampGetCurrentServerAddress()
  local okId = sampGetPlayerIdByCharHandle(PLAYER_PED)
  return ip ~= nil and ip ~= "" and okId
end

function main()
  if not copyFile(SRC, DST) then print("sampx: " .. SRC .. " missing"); return end
  local ok, loaded = pcall(ffi.load, DST)
  if not ok then print("sampx: " .. tostring(loaded)); return end
  if loaded.sampx_resa_init(DATA, CONFIG) == 0 then print("sampx: game library not found"); return end
  lib = loaded

  while not isSampAvailable() do wait(500) end
  local via = hookChat()
  if not via then print("sampx: no way to read server messages (samp.events / onReceiveRpc missing)") end
  if not sampSendChat then print("sampx: sampSendChat missing, the server will not see this client") end
  print("sampx: ready (chat via " .. tostring(via) .. ")")

  local MAX = 2000
  local vehIds, vehHandles, vehPtrs = ffi.new("int[?]", MAX), ffi.new("int[?]", MAX), ffi.new("uint64_t[?]", MAX)
  local pedIds, pedHandles, pedPtrs = ffi.new("int[?]", MAX), ffi.new("int[?]", MAX), ffi.new("uint64_t[?]", MAX)
  local out = ffi.new("char[?]", 256)

  while true do
    local connected = sampConnected()
    local okId, myId = sampGetPlayerIdByCharHandle(PLAYER_PED)
    lib.sampx_resa_state(connected and 1 or 0, okId and myId or -1)

    if connected then
      local n = 0
      for _, h in ipairs(getAllVehicles()) do
        local okVeh, id = sampGetVehicleIdByCarHandle(h)
        if okVeh and n < MAX then
          vehIds[n], vehHandles[n], vehPtrs[n] = id, h, getCarPointer(h)
          n = n + 1
        end
      end
      lib.sampx_resa_vehicles(n, vehIds, vehHandles, vehPtrs)

      local p = 0
      for _, h in ipairs(getAllChars()) do
        local okPed, id = sampGetPlayerIdByCharHandle(h)
        if okPed and p < MAX then
          pedIds[p], pedHandles[p], pedPtrs[p] = id, h, getCharPointer(h)
          p = p + 1
        end
      end
      lib.sampx_resa_peds(p, pedIds, pedHandles, pedPtrs)
    end

    lib.sampx_resa_tick()

    if connected and sampSendChat then
      local len = lib.sampx_resa_outgoing(out, 256)
      while len > 0 do
        sampSendChat(ffi.string(out, len))
        len = lib.sampx_resa_outgoing(out, 256)
      end
    end
    wait(0)
  end
end
