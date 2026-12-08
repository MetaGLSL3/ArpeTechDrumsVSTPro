import json
import pathlib
import random
import re
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
PRESET_DIRECTORY = ROOT / "Presets"
SOUND_LIST = ROOT / "docs" / "SoundList.md"

SCHEMA = 1
PAD_COUNT = 16
STEPS_PER_BAR = 16
PRESETS_PER_STYLE = 5
VARIATIONS_PER_FAMILY = 10
RATE_SIXTEENTH = 1
LOWEST_ROOT_NOTE = 28
KICK_NOTE_SPAN = 8
SUB_NOTE_SPAN = 6

KICK, RIM, SNARE, CLAP, SUB, LOW_TOM, CLOSED_HAT, HIGH_TOM = range(8)
PERC_1, PERC_2, OPEN_HAT, PERC_3, RIDE, CRASH, FX_1, FX_2 = range(8, 16)

PAD_CODES = ["KCK", "RIM", "SNR", "CLP", "SUB", "TOM", "CHH", "TOM",
             "PRC", "PRC", "OHH", "PRC", "RDE", "CRS", "FXS", "FXS"]

PAD_LEVELS = [0.0, -10.0, -6.0, -7.0, -6.0, -9.0, -10.0, -9.0,
              -12.0, -13.0, -9.0, -13.0, -14.0, -12.0, -10.0, -10.0]

PAD_PANS = [0.0, -15.0, 0.0, 0.0, 0.0, -30.0, 8.0, 30.0,
            -35.0, 35.0, -8.0, 20.0, 15.0, 0.0, 0.0, 0.0]

PAD_RANGES = {
    "level": (-60.0, 6.0), "pan": (-100.0, 100.0), "tune": (-24.0, 24.0), "decay": (5.0, 8000.0),
    "ftype": (0, 3), "cutoff": (20.0, 20000.0), "drive": (0.0, 100.0), "crush": (0.0, 100.0),
    "delaysend": (0.0, 100.0), "reverbsend": (0.0, 100.0), "rumblesend": (0.0, 100.0), "duck": (0.0, 100.0),
}

GLOBAL_RANGES = {
    "tempo": (60.0, 200.0), "swing": (50.0, 75.0), "humanize": (0.0, 100.0), "dly_time": (0, 12),
    "dly_fb": (0.0, 95.0), "rev_size": (0.0, 100.0), "rev_damp": (0.0, 100.0), "rmb_amount": (0.0, 100.0),
    "rmb_tone": (40.0, 250.0), "duck_release": (20.0, 500.0), "eq_low": (-12.0, 12.0), "eq_mid": (-12.0, 12.0),
    "eq_high": (-12.0, 12.0), "comp_amount": (0.0, 100.0), "sat_amount": (0.0, 100.0), "master": (-60.0, 6.0),
}

SYMBOLS = {"x": (100, 1, False), "X": (120, 1, True), "o": (64, 1, False),
           "r": (92, 2, False), "t": (92, 3, False), "R": (88, 4, False)}

PITCH_LOCK = 1

SONG = [[0, 4], [1, 4], [0, 4], [2, 1], [3, 2], [1, 4]]

FOUR = "X...x...x...x..."
OFFBEAT = "..x...x...x...x."
OFFBEAT_SUB = "..x...x...x...x."
GALLOP_SUB = "..xx..xx..xx..xx"
ROLLING_SUB = ".xxx.xxx.xxx.xxx"
HELD_SUB = "..x.......x....."
BACKBEAT = "....x.......x..."
SIXTEENTHS = "oxoxoxoxoxoxoxox"
SHUFFLED = "x.oox.oox.oox.oo"
SPARSE = "o...o...o...o..."
EIGHTHS = "x.o.x.o.x.o.x.o."


def style(group, name, tempos, swings, names, kicks, subs, snares, claps, hats, opens, rims, toms, percs,
          rides, crashes, falls, lanes, effects, pads=None):
    return {
        "group": group, "name": name, "tempos": tempos, "swings": swings, "names": names, "kicks": kicks,
        "subs": subs, "snares": snares, "claps": claps, "hats": hats, "opens": opens, "rims": rims,
        "toms": toms, "percs": percs, "rides": rides, "crashes": crashes, "falls": falls, "lanes": lanes,
        "effects": effects, "pads": pads or {},
    }


def lanes(sub, hat, rim, clap, perc_1, perc_2, perc_3, snare=("................",), tom=("................",),
          ride=("................",)):
    return {SUB: sub, CLOSED_HAT: hat, RIM: rim, CLAP: clap, PERC_1: perc_1, PERC_2: perc_2, PERC_3: perc_3,
            SNARE: snare, LOW_TOM: tom, RIDE: ride}


STYLES = [
    style("Techno", "Peak Time", [128, 130, 132, 133, 134], [50, 52, 50, 54, 51],
          ["Main Stage Pressure", "Concrete Surge", "Zero Hour Drive", "Floodlight", "Apex Engine"],
          [1, 3, 5, 92, 7], [41, 44, 11, 47, 2], [1, 11, 12, 2, 81], [1, 11, 2, 21, 13], [1, 21, 31, 2, 23],
          [1, 71, 2, 73, 31], [1, 21], [1, 41], [41, 51, 81], [1, 11], [1, 11], [11, 21],
          lanes([OFFBEAT_SUB, HELD_SUB], [SIXTEENTHS, EIGHTHS], ["...x......x....."], [BACKBEAT],
                ["......x.......x."], [".........x......"], ["x.......o......."],
                ride=("................", OFFBEAT)),
          {"rmb_amount": 55.0, "rmb_tone": 90.0, "comp_amount": 40.0, "sat_amount": 12.0},
          {KICK: {"rumblesend": 55.0, "drive": 12.0}, SUB: {"duck": 70.0}}),
    style("Techno", "Hard Techno", [145, 148, 152, 155, 160], [50, 50, 50, 50, 50],
          ["Iron Verdict", "Red Line Ritual", "Overdrive Cell", "Hammerfall District", "Voltage Riot"],
          [11, 13, 15, 18, 20], [12, 53, 4, 56, 15], [41, 42, 2, 43, 45], [41, 42, 43, 3, 44], [31, 32, 3, 61, 34],
          [81, 82, 1, 83, 5], [21, 81], [61, 62], [81, 82, 71], [51, 52], [81, 11], [81, 11],
          lanes([GALLOP_SUB, OFFBEAT_SUB], [SIXTEENTHS, SPARSE], ["..........x....."], [BACKBEAT],
                ["...x.......x...."], ["......x......x.."], ["x..x..x........."]),
          {"comp_amount": 55.0, "sat_amount": 30.0, "duck_release": 140.0, "eq_low": 1.5},
          {KICK: {"drive": 40.0}, SUB: {"duck": 80.0}}),
    style("Techno", "Industrial", [135, 138, 142, 146, 150], [50, 50, 50, 50, 50],
          ["Foundry Shift", "Rust Protocol", "Sheet Metal Choir", "Coal Chamber", "Pressure Vessel"],
          [21, 23, 25, 28, 30], [52, 61, 14, 65, 57], [41, 44, 61, 46, 48], [41, 45, 46, 47, 49], [51, 52, 91, 54, 92],
          [81, 85, 51, 82, 91], [21, 71], [61, 71], [81, 83, 86], [51, 53], [81, 51], [81, 71],
          lanes([HELD_SUB, GALLOP_SUB], [SHUFFLED, SIXTEENTHS], ["x......x..x....."], ["....x..........."],
                ["...x...x......x."], [".....x.......x.."], ["x.........x..x.."],
                snare=("............x...",)),
          {"comp_amount": 45.0, "sat_amount": 35.0, "rev_size": 70.0, "rev_damp": 65.0},
          {KICK: {"drive": 35.0}, SNARE: {"crush": 30.0, "reverbsend": 20.0}, PERC_1: {"reverbsend": 25.0},
           SUB: {"duck": 70.0}}),
    style("Techno", "Melodic Techno", [120, 122, 123, 124, 126], [50, 53, 52, 56, 54],
          ["Glass Horizon", "Afterglow Tide", "Slow Aurora", "Silver Current", "Evening Orbit"],
          [41, 61, 93, 43, 64], [13, 16, 5, 18, 83], [21, 22, 81, 24, 11], [21, 31, 71, 23, 73], [41, 42, 21, 44, 3],
          [61, 41, 62, 4, 71], [41, 2], [31, 33], [2, 11, 91], [41, 71], [21, 71], [81, 41],
          lanes([HELD_SUB, OFFBEAT_SUB], [EIGHTHS, SIXTEENTHS], ["......x........."], [BACKBEAT],
                ["...x..x...x..x.."], ["..........o....."], ["x..............."]),
          {"rev_size": 75.0, "rev_damp": 40.0, "dly_time": 8, "dly_fb": 42.0, "comp_amount": 25.0},
          {CLAP: {"reverbsend": 30.0}, PERC_1: {"delaysend": 30.0, "reverbsend": 25.0}, SUB: {"duck": 60.0}}),
    style("Techno", "Minimal", [124, 125, 127, 128, 130], [55, 57, 58, 60, 62],
          ["Pocket Mechanism", "Dry Clockwork", "Tiny Rooms", "Quiet Pulse", "Hairline"],
          [51, 53, 55, 57, 59], [1, 3, 6, 8, 19], [11, 14, 16, 51, 18], [61, 11, 62, 71, 14], [21, 22, 81, 83, 25],
          [71, 72, 1, 76, 74], [31, 11], [41, 1], [61, 51, 91], [61, 62], [91, 92], [51, 61],
          lanes(["..x.......x..x..", "......x.....x..."], [SHUFFLED, "..o.x..o..o.x..o"], ["...x.....x....x."],
                ["....o.......x..."], [".x.....x...x....", "......x..x.....x"], ["..........x....."],
                [".......o.......o"]),
          {"comp_amount": 18.0, "humanize": 12.0, "rev_size": 30.0},
          {PERC_2: {"delaysend": 20.0}, SUB: {"duck": 55.0}}),
    style("Techno", "Dub Techno", [116, 118, 120, 122, 124], [53, 55, 58, 56, 60],
          ["Harbour Fog", "Deep Sounding", "Rain On Tape", "Submerged Chapel", "Low Tide Signal"],
          [42, 44, 46, 48, 50], [17, 81, 84, 9, 86], [51, 55, 22, 57, 59], [81, 82, 31, 84, 85], [41, 91, 43, 93, 45],
          [31, 61, 33, 93, 35], [41, 91], [81, 82], [92, 3, 95], [21, 41], [21, 51], [81, 21],
          lanes([HELD_SUB, "..x...x...x....."], [EIGHTHS, SPARSE], ["...x......x....."], [BACKBEAT],
                ["..x............."], [".........x......"], [".............o.."]),
          {"dly_time": 8, "dly_fb": 68.0, "rev_size": 85.0, "rev_damp": 70.0, "comp_amount": 20.0, "eq_high": -2.0},
          {RIM: {"delaysend": 55.0, "reverbsend": 30.0}, CLAP: {"delaysend": 35.0, "reverbsend": 45.0},
           PERC_1: {"delaysend": 60.0, "reverbsend": 35.0}, OPEN_HAT: {"reverbsend": 25.0},
           CLOSED_HAT: {"ftype": 1, "cutoff": 8000.0}, SUB: {"duck": 50.0}}),
    style("Techno", "Acid Techno", [130, 134, 138, 142, 145], [50, 52, 54, 56, 50],
          ["Corrosive Bloom", "Liquid Resistor", "Neon Solvent", "Squelch Reactor", "Green Spiral"],
          [91, 94, 96, 4, 99], [51, 54, 55, 58, 60], [1, 4, 6, 8, 3], [1, 4, 6, 8, 51], [1, 4, 11, 14, 7],
          [1, 5, 11, 15, 7], [21, 1], [11, 13], [71, 73, 75], [1, 91], [1, 61], [71, 61],
          lanes(["..xx.x..x.xx..x.", "x.x..xx...x.x.x."], [SIXTEENTHS, EIGHTHS], ["..........x..x.."], [BACKBEAT],
                ["...x....x...x..."], [".......x......x."], ["..x.......x....."]),
          {"dly_time": 5, "dly_fb": 40.0, "sat_amount": 22.0, "comp_amount": 35.0},
          {SUB: {"drive": 45.0, "duck": 55.0}, PERC_1: {"delaysend": 25.0}}),
    style("Techno", "Detroit", [126, 128, 129, 132, 134], [54, 55, 57, 58, 60],
          ["Motor Hymn", "Night Assembly", "Chrome Boulevard", "Machine Soul", "Eastside Lights"],
          [95, 97, 98, 100, 2], [10, 20, 82, 85, 87], [3, 5, 7, 9, 10], [5, 7, 9, 2, 10], [5, 6, 12, 15, 9],
          [3, 6, 12, 16, 9], [51, 52], [2, 14], [1, 11, 41], [4, 6], [3, 4], [11, 91],
          lanes(["..x..x....x..x..", HELD_SUB], [SHUFFLED, SIXTEENTHS], ["...x..x....x...."], [BACKBEAT],
                ["..x....x.x....x."], ["x.....x....x...."], ["....x..x.......x"],
                ride=(OFFBEAT, "................")),
          {"humanize": 15.0, "rev_size": 45.0, "comp_amount": 30.0, "sat_amount": 10.0},
          {SUB: {"duck": 50.0}, CLAP: {"reverbsend": 15.0}}),
    style("Techno", "Hypnotic", [128, 130, 132, 134, 136], [50, 52, 54, 51, 53],
          ["Pendulum Study", "Endless Corridor", "Mantra Circuit", "Slow Vortex", "Deep Repetition"],
          [6, 9, 45, 52, 58], [42, 43, 45, 46, 48], [13, 15, 17, 19, 52], [63, 64, 65, 72, 74], [24, 26, 52, 55, 86],
          [63, 34, 65, 36, 67], [81, 91], [81, 84], [67, 57, 97], [31, 32], [92, 22], [84, 24],
          lanes([HELD_SUB, OFFBEAT_SUB], [SIXTEENTHS, SHUFFLED], ["..x....x....x..."], ["............o..."],
                ["x..x..x..x..x..."], [".x....x....x...."], ["...o...o...o...o"],
                tom=("......o......o..", "..........o..o..")),
          {"rmb_amount": 45.0, "rmb_tone": 75.0, "dly_time": 5, "dly_fb": 48.0, "rev_size": 65.0},
          {KICK: {"rumblesend": 45.0}, PERC_1: {"delaysend": 30.0, "reverbsend": 20.0}, SUB: {"duck": 65.0}}),
    style("Techno", "Schranz", [150, 153, 156, 160, 165], [50, 50, 50, 50, 50],
          ["Grinder Parade", "Blunt Force Loop", "Static Stampede", "Furnace Gallop", "Total Friction"],
          [31, 33, 35, 37, 39], [50, 59, 66, 63, 68], [43, 47, 63, 49, 65], [42, 44, 48, 50, 46], [53, 55, 33, 57, 35],
          [83, 84, 86, 87, 89], [22, 82], [63, 64], [84, 87, 89], [53, 54], [86, 87], [82, 83],
          lanes([GALLOP_SUB, ROLLING_SUB], [SIXTEENTHS, "xxxxxxxxxxxxxxxx"], ["x..x..x..x..x..."], [BACKBEAT],
                ["..x..x..x..x..x."], [".x..x..x..x..x.."], ["x.x...x.x...x.x."]),
          {"comp_amount": 65.0, "sat_amount": 42.0, "duck_release": 120.0, "master": -3.0},
          {KICK: {"drive": 55.0}, PERC_1: {"drive": 40.0}, SUB: {"duck": 80.0}}),
    style("Trance", "Uplifting", [136, 138, 139, 140, 142], [50, 50, 50, 50, 50],
          ["First Light Anthem", "Skyward Promise", "Cloud Cathedral", "Rising Meridian", "Open Heavens"],
          [61, 63, 65, 67, 69], [11, 14, 17, 20, 6], [21, 23, 25, 27, 29], [71, 73, 75, 77, 79], [31, 35, 2, 38, 8],
          [71, 74, 2, 77, 45], [1, 61], [31, 41], [31, 37, 21], [71, 73], [71, 75], [11, 21],
          lanes([GALLOP_SUB, OFFBEAT_SUB], [SIXTEENTHS, EIGHTHS], ["................"], [BACKBEAT],
                [SIXTEENTHS], ["..........o....."], ["x..............."],
                snare=(BACKBEAT, "................"), ride=("................", OFFBEAT)),
          {"rev_size": 80.0, "rev_damp": 35.0, "comp_amount": 35.0, "eq_high": 1.5},
          {CLAP: {"reverbsend": 35.0}, SNARE: {"reverbsend": 30.0}, SUB: {"duck": 75.0}}),
    style("Trance", "Progressive", [128, 129, 130, 132, 134], [50, 52, 54, 55, 51],
          ["Long Way Home", "Gradient Road", "Tidal Memory", "Northern Passage", "Patient Sunrise"],
          [62, 66, 94, 47, 70], [15, 18, 88, 3, 89], [26, 28, 30, 82, 84], [72, 76, 32, 78, 33], [9, 22, 46, 27, 48],
          [46, 72, 64, 8, 75], [42, 3], [33, 35], [4, 13, 22], [42, 72], [74, 22], [31, 13],
          lanes([OFFBEAT_SUB, "..x..x....x..x.."], [EIGHTHS, SHUFFLED], ["......x.......x."], [BACKBEAT],
                ["...x......x....."], [".......o.....o.."], ["..x.........x..."]),
          {"dly_time": 8, "dly_fb": 40.0, "rev_size": 70.0, "comp_amount": 28.0},
          {PERC_1: {"delaysend": 35.0}, CLAP: {"reverbsend": 25.0}, SUB: {"duck": 70.0}}),
    style("Trance", "Psytrance", [140, 142, 143, 145, 146], [50, 50, 50, 50, 50],
          ["Fractal Pilgrim", "Third Eye Voltage", "Spore Dance", "Liquid Geometry", "Dream Antenna"],
          [71, 73, 75, 77, 79], [21, 23, 25, 27, 29], [61, 63, 65, 67, 69], [14, 66, 12, 68, 15], [71, 73, 75, 77, 79],
          [75, 76, 5, 78, 79], [61, 63], [91, 93], [61, 77, 99], [76, 77], [51, 52], [51, 61],
          lanes([ROLLING_SUB], [EIGHTHS, SPARSE], ["......x.....x..."], ["............x..."],
                ["...x..x....x..x."], [".......R........"], ["..........x....t"],
                snare=(BACKBEAT, "................")),
          {"dly_time": 5, "dly_fb": 45.0, "comp_amount": 38.0, "duck_release": 90.0},
          {PERC_2: {"delaysend": 35.0}, PERC_3: {"delaysend": 25.0, "reverbsend": 20.0}, SUB: {"duck": 60.0}}),
    style("Trance", "Full-On", [143, 144, 145, 146, 148], [50, 50, 50, 50, 50],
          ["Solar Sprint", "Peyote Highway", "Kinetic Bloom", "Daytime Comet", "Turbo Mandala"],
          [72, 74, 76, 78, 80], [31, 33, 35, 37, 39], [62, 64, 66, 22, 68], [73, 13, 75, 16, 77], [72, 74, 36, 76, 78],
          [72, 74, 7, 77, 10], [62, 4], [92, 94], [62, 78, 5], [73, 78], [53, 54], [61, 71],
          lanes([ROLLING_SUB], [SIXTEENTHS, EIGHTHS], ["..x.......x....."], [BACKBEAT],
                ["...x...x...x...x"], [".....x.......R.."], ["x.....x........."],
                snare=(BACKBEAT,)),
          {"dly_time": 3, "dly_fb": 38.0, "comp_amount": 45.0, "duck_release": 85.0, "eq_high": 1.0},
          {PERC_2: {"delaysend": 30.0}, SUB: {"duck": 60.0}}),
    style("Trance", "Goa", [138, 140, 142, 145, 148], [50, 51, 52, 50, 51],
          ["Temple Of Sand", "Paisley Storm", "Moonbeach Rite", "Saffron Vortex", "Banyan Oracle"],
          [74, 77, 98, 68, 79], [22, 26, 54, 28, 57], [64, 69, 6, 61, 4], [4, 67, 6, 69, 8], [11, 73, 13, 76, 16],
          [11, 75, 13, 78, 17], [11, 64], [51, 55], [8, 18, 63], [8, 74], [52, 58], [55, 65],
          lanes([GALLOP_SUB, OFFBEAT_SUB], [SIXTEENTHS, SHUFFLED], ["..x..x....x..x.."], [BACKBEAT],
                ["x..x..x...x..x.."], ["...x..x..x..x..."], [".....x.......t.."],
                tom=("..............oo", "..........o...o.")),
          {"dly_time": 5, "dly_fb": 55.0, "rev_size": 60.0, "comp_amount": 32.0},
          {PERC_1: {"delaysend": 40.0}, PERC_2: {"reverbsend": 30.0}, SUB: {"duck": 60.0}}),
    style("Trance", "Tech Trance", [134, 136, 137, 138, 140], [50, 51, 52, 53, 50],
          ["Fibre Rush", "Binary Ascent", "Steel Horizon", "Relay Station", "Hard Light"],
          [8, 62, 83, 10, 89], [4, 12, 16, 55, 58], [12, 14, 23, 16, 18], [12, 74, 17, 19, 76], [33, 37, 62, 39, 66],
          [34, 73, 52, 37, 55], [71, 22], [63, 44], [66, 72, 88], [33, 75], [82, 76], [72, 23],
          lanes([OFFBEAT_SUB, GALLOP_SUB], [SIXTEENTHS], ["...x......x..x.."], [BACKBEAT],
                ["..x...x..x......"], [".....x........x."], ["x...........x..."],
                ride=(OFFBEAT, "................")),
          {"comp_amount": 45.0, "sat_amount": 15.0, "rev_size": 50.0, "dly_time": 3},
          {KICK: {"drive": 18.0}, PERC_1: {"delaysend": 20.0}, SUB: {"duck": 75.0}}),
    style("Trance", "Hard Trance", [140, 143, 145, 148, 150], [50, 50, 50, 50, 50],
          ["Adrenaline Spire", "Thunder Elevator", "Crimson Rave", "Redshift Charge", "Warp Siren"],
          [81, 83, 85, 87, 90], [7, 40, 62, 67, 70], [24, 28, 32, 33, 36], [18, 43, 78, 48, 80], [32, 38, 67, 4, 69],
          [2, 83, 8, 57, 10], [23, 73], [65, 66], [33, 73, 85], [55, 79], [77, 85], [14, 24],
          lanes([OFFBEAT_SUB, GALLOP_SUB], [SIXTEENTHS, EIGHTHS], ["................"], [BACKBEAT],
                ["......x.......x."], [".........x..x..."], ["x..............."],
                snare=(BACKBEAT,), ride=("................", OFFBEAT)),
          {"comp_amount": 55.0, "sat_amount": 25.0, "rev_size": 60.0, "eq_low": 1.0},
          {KICK: {"drive": 30.0}, SUB: {"duck": 80.0, "drive": 20.0}, CLAP: {"reverbsend": 20.0}}),
    style("Trance", "Vocal Trance", [132, 134, 135, 136, 138], [50, 50, 50, 50, 50],
          ["Voices At Dawn", "Whispered Summit", "Echo Of Her Sky", "Gentle Ascension", "Paper Lanterns"],
          [64, 69, 91, 60, 96], [2, 5, 19, 8, 82], [25, 29, 34, 38, 86], [31, 79, 34, 74, 36], [3, 41, 10, 44, 24],
          [43, 4, 68, 47, 72], [5, 44], [34, 36], [6, 15, 24], [44, 77], [28, 73], [99, 92],
          lanes([OFFBEAT_SUB, HELD_SUB], [EIGHTHS, SIXTEENTHS], ["................"], [BACKBEAT],
                [SIXTEENTHS], ["......o.......o."], ["x..............."],
                snare=("................", BACKBEAT)),
          {"rev_size": 82.0, "rev_damp": 30.0, "dly_time": 8, "dly_fb": 35.0, "comp_amount": 30.0},
          {CLAP: {"reverbsend": 40.0}, FX_2: {"reverbsend": 35.0}, SUB: {"duck": 70.0}}),
    style("Trance", "Classic Trance", [134, 136, 138, 139, 140], [50, 50, 50, 50, 50],
          ["Golden Era Flight", "Laserfield", "Anthem Of Ninety", "Starlit Terrace", "Summer Frequency"],
          [93, 63, 99, 82, 66], [13, 1, 18, 6, 15], [1, 22, 5, 26, 9], [1, 72, 3, 76, 7], [2, 13, 8, 16, 29],
          [1, 14, 8, 18, 25], [6, 53], [4, 16], [42, 53, 34], [5, 76], [2, 72], [16, 26],
          lanes([GALLOP_SUB, OFFBEAT_SUB], [SIXTEENTHS, EIGHTHS], ["................"], [BACKBEAT],
                ["..x...x...x...x."], [".......o.......o"], ["x..............."],
                snare=(BACKBEAT, "................"), ride=("................", OFFBEAT)),
          {"rev_size": 68.0, "comp_amount": 30.0, "dly_time": 5, "dly_fb": 30.0},
          {CLAP: {"reverbsend": 25.0}, SUB: {"duck": 70.0}}),
    style("Trance", "Dark Psy", [148, 151, 154, 157, 160], [50, 50, 50, 50, 50],
          ["Nocturnal Hive", "Swamp Telemetry", "Black Lotus Engine", "Fever Forest", "Midnight Mycelium"],
          [70, 72, 38, 76, 29], [24, 26, 30, 22, 34], [66, 45, 68, 47, 70], [45, 67, 47, 69, 49], [58, 73, 56, 77, 93],
          [84, 76, 87, 79, 90], [75, 84], [96, 98], [68, 79, 100], [85, 90], [53, 87], [66, 90],
          lanes([ROLLING_SUB], [SIXTEENTHS, SHUFFLED], ["..x..x..x......."], ["............x..."],
                ["...t......x..x.."], [".....x.R.....x.."], ["x........t....x."],
                tom=("..............x.", "......o.......o.")),
          {"dly_time": 3, "dly_fb": 52.0, "rev_size": 55.0, "rev_damp": 70.0, "comp_amount": 42.0,
           "duck_release": 80.0},
          {PERC_1: {"delaysend": 35.0}, PERC_2: {"delaysend": 30.0, "reverbsend": 25.0}, SUB: {"duck": 60.0}}),
]


def fail(message):
    sys.exit(f"generate_presets: {message}")


def known_sample_ids():
    ids = set(re.findall(r"`([A-Z]{3}\d{3})`", SOUND_LIST.read_text(encoding="utf-8")))
    if not ids:
        fail("no sample ID found in the sound list")
    return ids


def root_note(number, span):
    family, variation = divmod(number - 1, VARIATIONS_PER_FAMILY)
    return LOWEST_ROOT_NOTE + (variation * 3 + family) % span


def sample_id(code, number):
    return f"{code}{number:03d}"


def family_pick(starts, preset, offset=0):
    start = starts[(preset + offset) % len(starts)]
    family, variation = divmod(start - 1, VARIATIONS_PER_FAMILY)
    return family * VARIATIONS_PER_FAMILY + (variation + preset * 3 + offset) % VARIATIONS_PER_FAMILY + 1


def kit_numbers(table, preset):
    return [
        table["kicks"][preset], family_pick(table["rims"], preset), table["snares"][preset],
        table["claps"][preset], table["subs"][preset], family_pick(table["toms"], preset),
        table["hats"][preset], family_pick(table["toms"], preset, 1),
        family_pick(table["percs"][0:1], preset), family_pick(table["percs"][1:2], preset, 1),
        table["opens"][preset], family_pick(table["percs"][2:3], preset, 2),
        family_pick(table["rides"], preset), family_pick(table["crashes"], preset), 1 + preset * 2,
        family_pick(table["falls"], preset),
    ]


def kit(table, preset, known):
    pads = []
    for code, number in zip(PAD_CODES, kit_numbers(table, preset)):
        identifier = sample_id(code, number)
        if identifier not in known:
            fail(f"unknown sample {identifier} in {table['name']}")
        pads.append([{"sample": identifier, "gain": 1.0, "tune": 0.0}])
    return pads


def checked(identifier, value, ranges):
    minimum, maximum = ranges[identifier]
    if not minimum <= value <= maximum:
        fail(f"{identifier} = {value} is outside {minimum}..{maximum}")
    return value


def parameters(table, preset):
    values = {
        "tempo": float(table["tempos"][preset]),
        "swing": float(table["swings"][preset]),
        "master": -1.5,
    }
    values.update(table["effects"])
    result = {name: checked(name, value, GLOBAL_RANGES) for name, value in values.items()}

    for pad in range(PAD_COUNT):
        settings = {"level": PAD_LEVELS[pad], "pan": PAD_PANS[pad]}
        settings.update(table["pads"].get(pad, {}))
        if pad == SUB:
            settings["tune"] = float(root_note(table["kicks"][preset], KICK_NOTE_SPAN)
                                     - root_note(table["subs"][preset], SUB_NOTE_SPAN))
            settings["decay"] = 140.0 if is_rolling(table) else 420.0
        for name, value in settings.items():
            result[f"p{pad + 1:02d}_{name}"] = checked(name, value, PAD_RANGES)
    return result


def step_data(index, symbol):
    velocity, ratchet, accent = SYMBOLS[symbol]
    return [index, True, velocity, 100, 0, ratchet, 0, accent, 0, 0.0, 0.0, 0.0, 0.0, 0.0]


def track(pad, text):
    if len(text) % STEPS_PER_BAR != 0:
        fail(f"lane '{text}' is not a whole number of bars")
    unknown = set(text) - set(SYMBOLS) - {"."}
    if unknown:
        fail(f"unknown step symbol {unknown}")
    return {"index": pad, "length": len(text), "rate": RATE_SIXTEENTH, "direction": 0, "mute": False,
            "solo": False, "steps": [step_data(i, symbol) for i, symbol in enumerate(text) if symbol != "."]}


def rotate(text, amount):
    return text[-amount:] + text[:-amount] if amount else text


FEELS = {
    "driving": ["Peak Time", "Hard Techno", "Hypnotic", "Schranz", "Tech Trance", "Hard Trance"],
    "deep": ["Melodic Techno", "Minimal", "Dub Techno"],
    "broken": ["Industrial", "Acid Techno", "Detroit"],
    "anthem": ["Uplifting", "Progressive", "Vocal Trance", "Classic Trance"],
    "psy": ["Psytrance", "Full-On", "Goa", "Dark Psy"],
}

KICKS = {
    "driving": [FOUR, "X...x...x...x.o.", "X...x...x..ox...", "X...x...x...x..r", "X..ox...x...x...",
                "X...x.o.x...x..."],
    "deep": [FOUR, "X...x...x...x..o", "X...x..ox...x...", "X...x...x.o.x...", "X...x...x...x.o."],
    "broken": [FOUR, "X..xx...x...x...", "X...x...x..xx.o.", "X.....x.x...x..o", "X...x.x.....x...",
               "X..x..x.x...x..."],
    "anthem": [FOUR, "X...x...x...x..o", "X...x...x...x.o.", "X...x...x...x..r", "X...x...x...r..."],
    "psy": [FOUR, "X...x...x...x..r", "X...x...x...r...", "X...x...r...x...", "X...r...x...x..."],
}

SUBS = {
    "driving": [OFFBEAT_SUB, GALLOP_SUB, "..x...xx..x...xx", "..xx..x...xx..x.", HELD_SUB, "...x..x....x..x."],
    "deep": [HELD_SUB, OFFBEAT_SUB, "..x..x....x.....", "..x.......x..x..", "......x....x..x.", "..x...x.....x..."],
    "broken": ["..xx.x..x.xx..x.", "x.x..xx...x.x.x.", "...x..x..xx...x.", ".xx...x..x..xx..", "..x..x.xx..x..x.",
               "x..x...x..x...x."],
    "anthem": [OFFBEAT_SUB, GALLOP_SUB, "..x..x....x..x..", "..x...x...x...xx", ".xx...x..xx...x.",
               "..x..xx...x..xx."],
    "psy": [ROLLING_SUB, ".oxx.oxx.oxx.oxx", ".xox.xox.xox.xox", ".xxo.xxo.xxo.xxo", ".xxx.xxx.xxx.xxr",
            ".oox.oox.oox.oox"],
}

PITCH_LINES = [
    [0],
    [0, 0, 0, 0, 0, 0, 0, 12],
    [0, 0, 0, 0, 0, 0, 3, 5],
    [0, 12, 0, 0, 12, 0, 0, 7],
    [0, 0, 0, 0, -2, -2, -2, -2],
    [0, 0, 7, 0, 0, 10, 0, 12],
]

HATS = {
    "driving": [SIXTEENTHS, EIGHTHS, "xx.xxx.xxx.xxx.x", "ooxoooxoooxoooxo", "o.x.o.x.o.x.o.xx", "x.ox.ox.ox.ox.o."],
    "deep": [EIGHTHS, SPARSE, SHUFFLED, "..o...o...o...oo", "o..o..o.o..o..o.", "..x..o....x..o.."],
    "broken": [SHUFFLED, SIXTEENTHS, "x.ox.ox.ox.ox.o.", "xx.o.xx.o.xx.o.x", "o.xo..xoo.xo..xo", EIGHTHS],
    "anthem": [SIXTEENTHS, EIGHTHS, "o.x.o.x.o.x.o.xx", "ooxoooxoooxoooxo", "oox.oox.oox.oox.", SHUFFLED],
    "psy": [EIGHTHS, SIXTEENTHS, SHUFFLED, "o.xoo.xoo.xoo.xo", "ooxoooxoooxoooxt", SPARSE],
}

OPEN_HATS = [OFFBEAT, "..x...x...x...xx", "..x..ox...x..ox.", "..x...xo..x...x.", "o.x...x.o.x...x.",
             "..x...x...x..xx."]

RIMS = ["...x......x.....", "......x.......x.", "..x....x....x...", "x.....x...x.....", ".......x.....x.x",
        "...x..x....x....", ".x.......x....o."]

CLAPS = [BACKBEAT, "....x.......x..o", "....x.......x.o.", "....x..o....x...", "....x.......x..x",
         "....x....o..x..."]

PERCS = ["...x.......x....", "......x......x..", "..x....x.x....x.", "x..x..x..x..x...", ".x....x....x....",
         ".........x......", "...o..x...o..x..", "x.......o.....o.", "..........x....t", "....x..x.......x",
         ".x.....x...x....", "..o.....o..x..o.", "x...x..x......x.", ".....o....x..o.."]

TOMS = ["................", "..............oo", "......o......o..", "..........o..o..", "...........o.o.o",
        ".......o.......o"]

RIDES = ["................", OFFBEAT, "x...x...x...x...", "................", "..x.x.x...x.x.x."]


def feel_of(table):
    return next(name for name, styles in FEELS.items() if table["name"] in styles)


def draw(table, lane, options, preset):
    order = list(dict.fromkeys(options))
    generator = random.Random(f"{table['name']}/{lane}")
    for index in range(len(order) - 1, 0, -1):
        other = int(generator.random() * (index + 1))
        order[index], order[other] = order[other], order[index]
    return order[preset % len(order)]


def is_rolling(table):
    return table["lanes"][SUB] == [ROLLING_SUB]


def main_lanes(table, preset):
    feel = feel_of(table)
    own = table["lanes"]
    result = {
        KICK: draw(table, "kick", KICKS[feel], preset),
        SUB: draw(table, "sub", SUBS["psy" if is_rolling(table) else feel if feel != "psy" else "anthem"], preset),
        CLOSED_HAT: draw(table, "hat", HATS[feel], preset),
        OPEN_HAT: draw(table, "open", OPEN_HATS, preset),
        RIM: draw(table, "rim", list(own[RIM]) + RIMS, preset),
        CLAP: draw(table, "clap", list(own[CLAP]) + (CLAPS if own[CLAP][0] == BACKBEAT else []), preset),
        SNARE: own[SNARE][preset % len(own[SNARE])],
        LOW_TOM: draw(table, "tom", list(own[LOW_TOM]) + TOMS, preset),
        RIDE: draw(table, "ride", list(own[RIDE]) + RIDES, preset),
    }
    percs = list(own[PERC_1]) + list(own[PERC_2]) + list(own[PERC_3]) + PERCS
    for offset, pad in enumerate((PERC_1, PERC_2, PERC_3)):
        result[pad] = draw(table, "perc", percs, preset * 3 + offset)
    return result


def variation_lanes(table, preset):
    result = main_lanes(table, preset)
    result[KICK] = result[KICK][:14] + ("o." if preset % 2 == 0 else ".o")
    result[CLOSED_HAT] = draw(table, "hat", HATS[feel_of(table)], preset + 1)
    result[PERC_2] = rotate(result[PERC_2], 3)
    result[HIGH_TOM] = "...........o..o." if preset % 2 == 0 else "..............oo"
    return result


def build_lanes(table, preset):
    main = main_lanes(table, preset)
    rolls = ["x...x...x...x...x.x.x.x.xxxxrrRR", "....x.......x...x.x.x.x.rrrrRRRR",
             "x.......x...x...x.x.xxxxxxrrttRR"]
    return {
        KICK: main[KICK] + main[KICK][:12] + "....",
        SNARE: rolls[preset % len(rolls)],
        SUB: main[SUB] * 2,
        CLOSED_HAT: main[CLOSED_HAT] + SIXTEENTHS,
        OPEN_HAT: main[OPEN_HAT] * 2,
        PERC_1: main[PERC_1] * 2,
        FX_1: "x" + "." * 31,
    }


def break_lanes(table, preset):
    main = main_lanes(table, preset)
    return {
        CLOSED_HAT: SPARSE,
        OPEN_HAT: "..........o.....",
        RIM: main[RIM],
        CLAP: "............x...",
        PERC_1: main[PERC_1],
        PERC_3: main[PERC_3],
        CRASH: "x" + "." * 15,
        FX_2: "x" + "." * 31,
    }


def add_pitch_line(content, line):
    steps = next((entry["steps"] for entry in content if entry["index"] == SUB), [])
    for position, step in enumerate(steps):
        pitch = line[position % len(line)]
        if pitch:
            step[8] = PITCH_LOCK
            step[9] = float(pitch)


def patterns(table, preset):
    builders = [main_lanes, variation_lanes, build_lanes, break_lanes]
    line = draw(table, "pitch", [tuple(notes) for notes in PITCH_LINES], preset)
    result = []
    for index, builder in enumerate(builders):
        content = builder(table, preset)
        tracks = [track(pad, content[pad]) for pad in sorted(content) if set(content[pad]) != {"."}]
        add_pitch_line(tracks, line)
        result.append({"index": index, "tracks": tracks})
    return result


def build_preset(table, preset, seed, known):
    return {
        "schema": SCHEMA,
        "name": table["names"][preset],
        "category": table["name"],
        "tags": [table["group"], table["name"], f"{table['tempos'][preset]} BPM"],
        "seed": seed,
        "parameters": parameters(table, preset),
        "pads": kit(table, preset, known),
        "patterns": patterns(table, preset),
        "song": SONG,
    }


def build_bank():
    known = known_sample_ids()
    bank = []
    names = set()
    pairs = set()
    for style_index, table in enumerate(STYLES):
        for preset in range(PRESETS_PER_STYLE):
            seed = style_index * PRESETS_PER_STYLE + preset + 1
            content = build_preset(table, preset, seed, known)
            if content["name"] in names:
                fail(f"duplicate name {content['name']}")
            pair = (content["pads"][KICK][0]["sample"], content["pads"][SUB][0]["sample"])
            if pair in pairs:
                fail(f"duplicate kick and sub pair {pair} in {content['name']}")
            names.add(content["name"])
            pairs.add(pair)
            bank.append(content)
    return bank


def main():
    bank = build_bank()
    if PRESET_DIRECTORY.exists():
        shutil.rmtree(PRESET_DIRECTORY)
    for content in bank:
        folder = PRESET_DIRECTORY / content["category"]
        folder.mkdir(parents=True, exist_ok=True)
        path = folder / f"{content['name']}.preset"
        path.write_text(json.dumps(content, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(bank)} presets written to {PRESET_DIRECTORY}")


if __name__ == "__main__":
    main()
