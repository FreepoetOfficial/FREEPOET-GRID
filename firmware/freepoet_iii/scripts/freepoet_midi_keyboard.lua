-- FreePoet Grid iii MIDI keyboard
-- 16 columns of chromatic notes, with each row offset by a fourth.

local ROOT = 48          -- C3 on the bottom-left key
local ROW_INTERVAL = 5   -- semitones between rows; 5 gives a fourths layout
local CHANNEL = 1        -- MIDI channel 1-16
local VELOCITY = 100

local cols = grid_size_x()
local rows = grid_size_y()
local held = {}

local function key_id(x, y)
  return x .. ":" .. y
end

local function note_at(x, y)
  return ROOT + (rows - y) * ROW_INTERVAL + (x - 1)
end

local function is_c(note)
  return note % 12 == 0
end

local function draw()
  grid_led_all(0)

  for y = 1, rows do
    for x = 1, cols do
      local note = note_at(x, y)
      local level = 0

      if held[key_id(x, y)] then
        level = 15
      elseif is_c(note) then
        level = 3
      end

      grid_led(x, y, level)
    end
  end

  grid_refresh()
end

function event_grid(x, y, z)
  local id = key_id(x, y)
  local note = note_at(x, y)

  if z > 0 then
    held[id] = note
    midi_note_on(note, VELOCITY, CHANNEL)
  else
    midi_note_off(held[id] or note, 0, CHANNEL)
    held[id] = nil
  end

  draw()
  print("note", note, z)
end

function panic()
  for note = 0, 127 do
    midi_note_off(note, 0, CHANNEL)
  end

  held = {}
  draw()
end

function set_root(note)
  panic()
  ROOT = note
  draw()
  print("root", ROOT)
end

function transpose(semitones)
  set_root(ROOT + semitones)
end

function set_channel(channel)
  CHANNEL = math.max(1, math.min(16, channel))
  print("channel", CHANNEL)
end

grid_intensity(8)
draw()
print("freepoet midi keyboard ready")