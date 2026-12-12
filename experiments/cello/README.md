# BEAU offline cello reference

[Audition and decoded measurements](../../listening/cello/README.md) ·
[Physical model](model.hpp) · [Performance](cello.cpp) · [Scores and tests](listen_cello.py)

## String and rosin

The contact follows the travelling-wave construction in Jim Woodhouse,
[Time domain simulation of a bowed string, equations 4–5](https://euphonics.org/9-2-1-time-domain-simulation-of-a-bowed-string/)
and [Thermal friction model for bowing, section 2.3, equation 4](https://euphonics.org/wp-content/uploads/2022/03/Thermal_bowing.pdf#page=6).
At each 192 kHz tick the two incident transverse velocities and two
surface velocities from twist sum to `v_h`. For tangential force F,

    M = 1/(2 Z_T) + 1/(2 Z_R)
    v_surface = v_h + M F
    delta = v_bow - v_h
    F_stick = delta/M

Each outgoing wave takes the opposite incoming wave plus F/(2 Z) for
its polarization. In stick, the contact moves at bow speed until the
required force exceeds 1.2 N_b, where N_b is normal load in newtons.
For slip speed magnitude x in m/s, this adaptation uses one exponential,

    mu(x) = 0.32 + 0.88 exp(-x/0.08)
    x + M N_b mu(x) = abs(delta)
    F = sign(delta) N_b mu(x)

The coefficients are design choices. Newton iteration starts at the upper
bound `abs(delta) - 0.32 M N_b` and follows the positive-slope branch.
With the same slip direction it stays on that branch even inside the
static cone until the large root disappears. It then reattaches. At a
sign change it tries sticking first. This gives history dependence with
one signed state. It omits rosin temperature, finite hair width and
bristle deformation. [Woodhouse et al., Assessing Friction Laws for
Simulating Bowed-String Motion](https://www.repository.cam.ac.uk/items/872131e9-6e51-4d90-a5ee-dde02409ebe3)
discuss why simulated attacks remain sensitive to the contact law.

[Woodhouse, table 2](https://euphonics.org/9-6-3-exploring-the-thermal-bowing-models/)
supplies D-string starting values Z_T = 0.55 and Z_R = 1.8 N s/m, with
twist travelling 5.2 times faster. A heavier G-register approximation
uses 0.74 and scales Z_R proportionally. There is one active guide.
It retunes over 5 ms after damping at detached changes. Register changes
switch impedance, without modelling four sympathetic strings.

The relative contact position beta divides each pitch period between
the bridge and finger returns. Loss filters use a one-pole smoother with
DC delay d samples, `y += (input-y)/(1+d)`. Transverse return gains are
.998 and .992 before release damping, with d = 2 and 4. Twist uses .94
and .86 with d = 2 and 6. Four first-order allpasses on the finger arm
use `(a+z^-1)/(1+a z^-1)` with a = (1−8)/(1+8). Subtracting filter DC
delays from propagation time lets higher frequencies return earlier,
as expected from the [stiff-string equation, section 9.5.2, equation 8](https://euphonics.org/9-5-2-bells-and-whistles-for-bowed-string-simulation/).
These are approximate losses and dispersion, without a fit to measured
partial Q or bending rigidity. Linear interpolation adds a little loss.

## Bridge and radiation

[Maestre, Scavone and Smith, Joint Modeling of Bridge Admittance and Body
Radiativity](https://caml.music.mcgill.ca/lib/exe/fetch.php?media=publications%3Amaestre_jointmodeling_ieeeaslp_2017.pdf)
motivates sharing poles while projecting different outputs for mechanical
motion and sound. This scalar version uses 56 hand-set damped modes.
The lowest is 99 Hz. Regions near 1 and 2.2 kHz reflect the two cello
hills in [Woodhouse, figure 16](https://euphonics.org/5-3-signature-modes-and-formants/).
No measured instrument response or recorded audio was fitted.

    Y_i(s) = peak_i (w_i/Q_i) s / (s² + (w_i/Q_i) s + w_i²)
    v_bridge = past + g F_bridge
    F_bridge = Z_T (2 incident - past) / (1 + Z_T g)
    reflected = incident - F_bridge/Z_T

The prewarped bilinear filters have positive mechanical residues. Here
g sums their current-input coefficients and past sums the filter memories.
The same-step solve closes the bridge loop. Signed radiation weights
project the modal velocities into mono audio, in arbitrary units. This
projection is the only audio output. A centered 257-tap Kaiser-windowed
sinc at 20 kHz precedes 4:1 decimation. Oversampling reduces alias risk
but does not eliminate all aliasing at the contact.

## Decisions from trials

- At beta .102, nominal speed .17 m/s and load .43 N, the first prototype
  failed 63 of the old 246 melody windows, mainly octave errors. A 4 × 9
  position/load sweep over nine pitches identified a stronger playing
  region. A later 3 ms attack variant still missed 14 windows at .106
  and .65 N. Final attack times scale around 14 ms at 170 Hz.
- More twist damping, smaller allpass delays and revised acceleration
  together raised minimum melody correlation from .702 to .834 in a
  fixed .106/.65 detached trial and removed its octave miss. This is a
  combined change. The load and position sweep for upper notes and
  connected repeats favored .109/.74 over the weaker .106/.65. Quick
  B3s still lost their fundamental. Moving those strokes to .115/.75
  improved the weakest middle-of-note RMS by about 4 dB before gain.
- Force builds ahead of speed. They relax separately and the contact
  point moves through each swell. Seeded filtered perturbations act on
  load and speed. Connected strokes interpolate load and position for
  45 ms while reversing speed, preserving wave and body state. Tones
  traverse at most .565 m per stroke in the nominal speed schedule.
  The gestures are scripted and selected for these scores.
- Counted stick-to-slip transitions from 60 ms after onset to 50 ms
  before release give median releases per nominal period of 1.56 on
  the tune, 1.25 on the tones and 1.30 on the turns. Median slip time
  fractions are 13.6%, 11.5% and 11.8%. Extra small releases and some
  multiple slipping remain. Listen especially for scratch and double
  attacks. An acceptable pitch trace alone cannot clear them.
- `make -C experiments/cello test` checks 4,192,000 contact points,
  bounds, dissipation sign, equation residuals, hysteresis and bridge
  impulse decay. Reflected energy for a unit impulse was .999171 and
  .998887 for the two impedances. This checks one impulse and leaves
  global stability unproven. All three scores also ran under address and undefined
  behavior sanitizers. No hardware or perceptual test was performed.
