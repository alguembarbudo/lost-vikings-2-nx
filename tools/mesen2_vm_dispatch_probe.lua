-- Mesen2 passive probe for the LV2 SNES script dispatcher.
-- First pass intentionally observes EXEC events only: no read/write hooks,
-- no emu.read(), no callback return value, and no memory/register mutation.
--
-- Load this script in Mesen2's Lua window while running the original game.
-- Confirm that the debugger reports 24-bit SNES CPU addresses for these PCs.
--
-- Expected control-flow:
--   $80:C966 = dispatcher entry (JSR ($E06C,X) sequence)
--   $80:C969 = normal continuation after the indirect JSR returns
--
-- IMPORTANT: emu.getState() field names vary by Mesen2 version. This probe
-- dumps the available state keys rather than guessing names for A/X/Y/P/PC.

local ENTRY_PC  = 0x80C966
local RETURN_PC = 0x80C969

local event_seq = 0
local entry_count = 0
local return_count = 0

local function scalar_string(value)
    local kind = type(value)
    if kind == "number" or kind == "string" or kind == "boolean" then
        return tostring(value)
    end
    return "<" .. kind .. ":" .. tostring(value) .. ">"
end

local function state_summary()
    local ok, state = pcall(emu.getState)
    if not ok then
        return "state_error=" .. tostring(state)
    end
    if type(state) ~= "table" then
        return "state_type=" .. type(state) .. " state=" .. tostring(state)
    end

    local keys = {}
    for key in pairs(state) do
        keys[#keys + 1] = tostring(key)
    end
    table.sort(keys)

    local fields = {}
    for _, key in ipairs(keys) do
        local value = state[key]
        fields[#fields + 1] = key .. "=" .. scalar_string(value)
    end
    return table.concat(fields, " ")
end

local function on_entry(address, value)
    event_seq = event_seq + 1
    entry_count = entry_count + 1
    emu.log(string.format(
        "LV2VM seq=%d event=ENTRY address=%06X callback_value=%s entries=%d returns=%d %s",
        event_seq, address, tostring(value), entry_count, return_count, state_summary()
    ))
    -- Deliberately return nil: this callback must not alter execution.
end

local function on_return(address, value)
    event_seq = event_seq + 1
    return_count = return_count + 1
    emu.log(string.format(
        "LV2VM seq=%d event=RETURN address=%06X callback_value=%s entries=%d returns=%d %s",
        event_seq, address, tostring(value), entry_count, return_count, state_summary()
    ))
    -- Deliberately return nil: this callback must not alter execution.
end

local entry_callback_id = emu.addMemoryCallback(
    on_entry, "exec", ENTRY_PC, ENTRY_PC, "snes", "snesMemory"
)
local return_callback_id = emu.addMemoryCallback(
    on_return, "exec", RETURN_PC, RETURN_PC, "snes", "snesMemory"
)

emu.log(string.format(
    "LV2VM probe installed: entry_id=%s return_id=%s entry=%06X return=%06X",
    tostring(entry_callback_id), tostring(return_callback_id), ENTRY_PC, RETURN_PC
))
