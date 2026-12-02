# art_sounds.py
# Procedural game sounds written as 16-bit mono WAV files (pure Python), used by build_art.py.
# Loudness is baked in: everything quiet (peaks around 0.2-0.35), the wave horn quietest (0.1).
# The game scales them by the player's master volume. Names match ETest1Sound (S_<Name>).

import math
import random
import struct
import wave

RATE = 44100


def write_wav(path, samples):
    with wave.open(path, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))


def normalize(samples, peak):
    top = max(1e-6, max(abs(s) for s in samples))
    return [s / top * peak for s in samples]


def fade_ends(samples, ms=4):
    n = min(len(samples) // 2, int(RATE * ms / 1000))
    for i in range(n):
        samples[i] *= i / n
        samples[-1 - i] *= i / n
    return samples


def lowpass(samples, amount):
    """One-pole low-pass; amount 0..1 (higher = darker)."""
    out, y = [], 0.0
    for s in samples:
        y += (s - y) * (1.0 - amount)
        out.append(y)
    return out


def noise(seconds, seed):
    rng = random.Random(seed)
    return [rng.uniform(-1, 1) for _ in range(int(RATE * seconds))]


def env_exp(n, tau):
    return [math.exp(-i / RATE / tau) for i in range(n)]


def tone(seconds, f0, f1=None, shape="sine"):
    f1 = f0 if f1 is None else f1
    n, phase, out = int(RATE * seconds), 0.0, []
    for i in range(n):
        f = f0 + (f1 - f0) * i / n
        phase += 2 * math.pi * f / RATE
        if shape == "sine":
            out.append(math.sin(phase))
        else:  # soft saw: a few harmonics
            out.append(sum(math.sin(phase * k) / k for k in range(1, 6)) * 0.6)
    return out


def mix(*tracks):
    n = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(n)]


def scale(samples, envelope):
    return [s * e for s, e in zip(samples, envelope)]


def gun_shot():
    n = noise(0.3, 1)
    crack = scale(lowpass(n, 0.35), env_exp(len(n), 0.035))
    thump = scale(tone(0.3, 110, 55), env_exp(int(RATE * 0.3), 0.06))
    return normalize(mix(crack, [t * 0.9 for t in thump]), 0.32)


def turret_shot():
    n = noise(0.2, 2)
    crack = scale(lowpass(n, 0.2), env_exp(len(n), 0.025))
    thump = scale(tone(0.2, 160, 90), env_exp(int(RATE * 0.2), 0.04))
    return normalize(mix(crack, [t * 0.6 for t in thump]), 0.28)


def flame_whoosh():
    n = lowpass(noise(0.7, 3), 0.85)
    count = len(n)
    envelope = [min(1.0, i / (RATE * 0.08)) * math.exp(-max(0, i - RATE * 0.15) / RATE / 0.2) for i in range(count)]
    return normalize(scale(n, envelope), 0.24)


def click(freq, seconds, seed):
    ping = scale(tone(seconds, freq), env_exp(int(RATE * seconds), 0.012))
    tick = scale(noise(seconds, seed), env_exp(int(RATE * seconds), 0.004))
    return mix(ping, [t * 0.6 for t in tick])


def reload_start():
    first = click(1800, 0.06, 4)
    gap = [0.0] * int(RATE * 0.07)
    return normalize(first + gap + click(1400, 0.08, 5), 0.24)


def reload_end():
    first = click(1300, 0.06, 6)
    gap = [0.0] * int(RATE * 0.05)
    return normalize(first + gap + click(2200, 0.1, 7), 0.28)


def player_hurt():
    thud = scale(tone(0.25, 140, 60), env_exp(int(RATE * 0.25), 0.07))
    grit = scale(lowpass(noise(0.25, 8), 0.7), env_exp(int(RATE * 0.25), 0.05))
    return normalize(mix(thud, [g * 0.5 for g in grit]), 0.34)


def enemy_hit():
    smack = scale(lowpass(noise(0.12, 9), 0.4), env_exp(int(RATE * 0.12), 0.02))
    body = scale(tone(0.12, 240, 150), env_exp(int(RATE * 0.12), 0.03))
    return normalize(mix(smack, [b * 0.7 for b in body]), 0.26)


def enemy_death():
    groan = scale(tone(0.4, 260, 90, "saw"), [min(1.0, i / (RATE * 0.02)) * math.exp(-i / RATE / 0.15) for i in range(int(RATE * 0.4))])
    return normalize(lowpass(groan, 0.5), 0.22)


def knock(f_a, f_b, seed):
    a = scale(tone(0.3, f_a), env_exp(int(RATE * 0.3), 0.05))
    b = scale(tone(0.3, f_b), env_exp(int(RATE * 0.3), 0.03))
    tick = scale(noise(0.3, seed), env_exp(int(RATE * 0.3), 0.006))
    return mix(a, [x * 0.6 for x in b], [t * 0.4 for t in tick])


def building_hit():
    return normalize(knock(170, 410, 10), 0.26)


def building_placed():
    thunk = knock(120, 300, 11)
    chime = scale(tone(0.3, 880), [math.exp(-i / RATE / 0.08) * 0.25 for i in range(int(RATE * 0.3))])
    return normalize(mix(thunk, [0.0] * int(RATE * 0.05) + chime), 0.26)


def wave_horn():
    seconds = 2.4
    count = int(RATE * seconds)
    vibrato = [1 + 0.004 * math.sin(2 * math.pi * 5 * i / RATE) for i in range(count)]
    phase, out = 0.0, []
    for i in range(count):
        phase += 2 * math.pi * 98 * vibrato[i] / RATE
        out.append(sum(math.sin(phase * k) / (k * k) for k in range(1, 7)))
    envelope = [min(1.0, i / (RATE * 0.4)) * min(1.0, (count - i) / (RATE * 0.7)) for i in range(count)]
    return normalize(lowpass(scale(out, envelope), 0.6), 0.1)   # very quiet on purpose


def melee_swing():
    n = lowpass(noise(0.28, 12), 0.8)
    count = len(n)
    envelope = [math.sin(math.pi * i / count) ** 2 for i in range(count)]
    return normalize(scale(n, envelope), 0.18)


def pickup():
    blip = scale(tone(0.14, 620, 940), [math.sin(math.pi * i / (RATE * 0.14)) for i in range(int(RATE * 0.14))])
    return normalize(blip, 0.18)


def uzi_shot():
    """Short, light crack: it repeats 12 times a second, so quieter than the pistol."""
    crack = scale(lowpass(noise(0.12, 14), 0.25), env_exp(int(RATE * 0.12), 0.018))
    thump = scale(tone(0.12, 180, 110), env_exp(int(RATE * 0.12), 0.025))
    return normalize(mix(crack, [t * 0.5 for t in thump]), 0.2)


def rocket_launch():
    count = int(RATE * 0.6)
    hiss = lowpass(noise(0.6, 15), 0.6)
    envelope = [min(1.0, i / (RATE * 0.03)) * math.exp(-i / RATE / 0.25) for i in range(count)]
    thump = scale(tone(0.2, 90, 50), env_exp(int(RATE * 0.2), 0.06))
    return normalize(mix(scale(hiss, envelope), [t * 0.8 for t in thump]), 0.3)


def explosion():
    count = int(RATE * 1.2)
    rumble = lowpass(lowpass(noise(1.2, 16), 0.85), 0.6)
    envelope = [min(1.0, i / (RATE * 0.005)) * math.exp(-i / RATE / 0.3) for i in range(count)]
    boom = scale(tone(0.5, 70, 35), env_exp(int(RATE * 0.5), 0.15))
    return normalize(mix(scale(rumble, envelope), [b * 0.9 for b in boom]), 0.34)


def heal():
    """Soft rising two-note chime."""
    first = scale(tone(0.18, 660), [math.sin(math.pi * i / (RATE * 0.18)) * math.exp(-i / RATE / 0.12) for i in range(int(RATE * 0.18))])
    second = scale(tone(0.3, 990), [min(1.0, i / (RATE * 0.01)) * math.exp(-i / RATE / 0.12) for i in range(int(RATE * 0.3))])
    return normalize(mix(first, [0.0] * int(RATE * 0.09) + second), 0.18)


def harvest():
    chip = scale(noise(0.15, 13), env_exp(int(RATE * 0.15), 0.006))
    ping = scale(tone(0.15, 820), env_exp(int(RATE * 0.15), 0.03))
    return normalize(mix(chip, [p * 0.7 for p in ping]), 0.24)


def fireball_cast():
    """Soft rising whoosh with a little roar under it."""
    count = int(RATE * 0.45)
    hiss = lowpass(noise(0.45, 21), 0.75)
    envelope = [math.sin(math.pi * min(1.0, i / count)) ** 1.5 for i in range(count)]
    roar = scale(tone(0.45, 120, 180), [e * 0.5 for e in envelope])
    return normalize(mix(scale(hiss, envelope), roar), 0.24)


def fireball_impact():
    """A smaller, softer explosion: a fiery puff."""
    count = int(RATE * 0.7)
    rumble = lowpass(lowpass(noise(0.7, 22), 0.75), 0.5)
    envelope = [min(1.0, i / (RATE * 0.008)) * math.exp(-i / RATE / 0.18) for i in range(count)]
    boom = scale(tone(0.35, 95, 50), env_exp(int(RATE * 0.35), 0.1))
    return normalize(mix(scale(rumble, envelope), [b * 0.7 for b in boom]), 0.28)


def lightning_cast():
    """Sharp electric crackle: bursts of bright noise with a buzzing tone."""
    count = int(RATE * 0.35)
    rng = random.Random(23)
    crackle = noise(0.35, 24)
    gate = []
    level = 0.0
    for i in range(count):
        if i % int(RATE * 0.012) == 0:
            level = rng.uniform(0.2, 1.0)
        gate.append(level * math.exp(-i / RATE / 0.12))
    buzz = scale(tone(0.35, 180, 140, shape="saw"), env_exp(count, 0.1))
    return normalize(mix(scale(crackle, gate), [b * 0.35 for b in buzz]), 0.26)


def mana_pickup():
    """Like the heal chime, a little higher and glassier."""
    first = scale(tone(0.16, 880), [math.sin(math.pi * i / (RATE * 0.16)) * math.exp(-i / RATE / 0.1) for i in range(int(RATE * 0.16))])
    second = scale(tone(0.3, 1320), [min(1.0, i / (RATE * 0.01)) * math.exp(-i / RATE / 0.12) for i in range(int(RATE * 0.3))])
    return normalize(mix(first, [0.0] * int(RATE * 0.08) + second), 0.16)


ALL = {
    "FireballCast": fireball_cast,
    "FireballImpact": fireball_impact,
    "LightningCast": lightning_cast,
    "ManaPickup": mana_pickup,
    "GunShot": gun_shot,
    "TurretShot": turret_shot,
    "FlameWhoosh": flame_whoosh,
    "ReloadStart": reload_start,
    "ReloadEnd": reload_end,
    "PlayerHurt": player_hurt,
    "EnemyHit": enemy_hit,
    "EnemyDeath": enemy_death,
    "BuildingHit": building_hit,
    "BuildingPlaced": building_placed,
    "WaveHorn": wave_horn,
    "MeleeSwing": melee_swing,
    "Pickup": pickup,
    "Harvest": harvest,
    "Heal": heal,
    "UziShot": uzi_shot,
    "RocketLaunch": rocket_launch,
    "Explosion": explosion,
}


def build_all(folder):
    paths = {}
    for name, maker in ALL.items():
        path = "%s/S_%s.wav" % (folder, name)
        write_wav(path, fade_ends(maker()))
        paths[name] = path
    return paths
