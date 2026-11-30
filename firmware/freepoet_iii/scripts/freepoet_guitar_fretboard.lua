-- FreePoet Grid iii guitar fretboard
-- Rows 1-6 follow guitar tab order: high E, B, G, D, A, low E.
-- Columns are frets: column 1 is open, column 2 is fret 1, ... column 16 is fret 15.

local CHANNEL = 1
local VELOCITY = 100
local STRING_ROWS = 6

local STANDARD_TUNING = {64, 59, 55, 50, 45, 40}
local DROP_D_TUNING = {64, 59, 55, 50, 45, 38}
local STRING_NAMES = {"E4", "B3", "G3", "D3", "A2", "E2"}
local OPEN_NOTES = {64, 59, 55, 50, 45, 40}
local FRET_MARKERS = {[3] = true, [5] = true, [7] = true, [9] = true, [12] = true, [15] = true}

local cols = grid_size_x()
local rows = grid_size_y()
local held_keys = {}
local note_counts = {}
local transpose_amount = 0

local function key_id(x, y)
  return x .. ":" .. y
end

local function clamp(value, low, high)
  return math.max(low, math.min(high, value))
end

local function note_at(x, y)
  local fret = x - 1
  return OPEN_NOTES[y] + fret + transpose_amount
end

local function send_note_on(note)
  if midi_note_on then
    midi_note_on(note, VELOCITY, CHANNEL)
  else
    midi_tx(0x90 + CHANNEL - 1, note, VELOCITY)
  end
end

local function send_note_off(note)
  if midi_note_off then
    midi_note_off(note, 0, CHANNEL)
  else
    midi_tx(0x80 + CHANNEL - 1, note, 0)
  end
end

local function note_on(note)
  note = clamp(note, 0, 127)
  note_counts[note] = (note_counts[note] or 0) + 1
  if note_counts[note] == 1 then
    send_note_on(note)
  end
end

local function note_off(note)
  note = clamp(note, 0, 127)
  local count = note_counts[note] or 0
  if count <= 1 then
    note_counts[note] = nil
    send_note_off(note)
  else
    note_counts[note] = count - 1
  end
end

local function draw()
  grid_led_all(0)

  for y = 1, math.min(STRING_ROWS, rows) do
    for x = 1, cols do
      local fret = x - 1
      local level = 0

      if held_keys[key_id(x, y)] then
        level = 15
      elseif x == 1 then
        level = 4
      elseif FRET_MARKERS[fret] then
        level = fret == 12 and 5 or 2
      end

      grid_led(x, y, level)
    end
  end

  grid_refresh()
end

function event_grid(x, y, z)
  if y < 1 or y > STRING_ROWS then
    return
  end

  local id = key_id(x, y)
  local note = note_at(x, y)

  if z > 0 then
    if not held_keys[id] then
      held_keys[id] = note
      note_on(note)
    end
  elseif held_keys[id] then
    note_off(held_keys[id])
    held_keys[id] = nil
  end

  draw()
  print(STRING_NAMES[y], "fret", x - 1, "note", note, z)
end

function panic()
  for note = 0, 127 do
    send_note_off(note)
  end

  held_keys = {}
  note_counts = {}
  draw()
end

function set_channel(channel)
  panic()
  CHANNEL = clamp(channel, 1, 16)
  print("channel", CHANNEL)
end

function set_velocity(velocity)
  VELOCITY = clamp(velocity, 1, 127)
  print("velocity", VELOCITY)
end

function transpose(semitones)
  panic()
  transpose_amount = transpose_amount + semitones
  draw()
  print("transpose", transpose_amount)
end

function set_tuning(notes)
  panic()
  for i = 1, STRING_ROWS do
    OPEN_NOTES[i] = clamp(notes[i] or OPEN_NOTES[i], 0, 127)
  end
  draw()
end

function standard_tuning()
  set_tuning(STANDARD_TUNING)
  STRING_NAMES = {"E4", "B3", "G3", "D3", "A2", "E2"}
  print("standard tuning")
end

function drop_d()
  set_tuning(DROP_D_TUNING)
  STRING_NAMES = {"E4", "B3", "G3", "D3", "A2", "D2"}
  print("drop d")
end

grid_intensity(8)
draw()
print("freepoet guitar fretboard ready")