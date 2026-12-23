# Duty Range: design

## What the reference footage showed
A 31 second VR range session: a lane panel set to 15, ceiling baffles, corrugated barriers with pop-up armed figures, a wall scoreboard
(time, score, headshots), a 30 second drill, and a pistol whose slide locks back when empty. Duty Range keeps the timed drill, scoreboard,
pop-ups and hands-on reload, and rebuilds them around the DS stylus.

## Modes
| Mode | What it trains |
|---|---|
| Qualification | 30 rounds over timed stages, pass at 240 of 300 |
| Shoot House | Walk room to room, challenge people, identify before firing |
| Judgement | Shoot / don't shoot |
| Speed 30 | 30 seconds of pop-ups |
| Reload Drill | Timed handling, with stoppages |
| Open Range | Free practice. Walk out the side door to the yard and get in a patrol car |
| Highway Patrol | Find a stolen car, call it in, manage the risk, stop it or end the pursuit |

## Weapon handling
The magazine, chamber, slide lock and striker are tracked separately. Racking a loaded gun throws out a round, a chambered round still fires
with the magazine out, and an empty gun locks open. Pointing outside the safe arc costs points.

## Driving
Two handling models. **Arcade** (default) points the car where you steer: yaw follows the input, sideways slip bleeds off, the nose may only swing so far
from the road at speed and straightens when you let go. **Simulator** is the physical model below.

Tyre grip shared between braking, driving and cornering, weight transfer, gears, ESC, wet roads and grass. Each car has its own mass, torque
curve and drivetrain. A pursuit ends well by stopping the offender behind road spikes **or** by terminating it. Ignoring an order to terminate,
or crashing, scores zero.

## What is real, and how sure we are
| Item | Basis |
|---|---|
| Glock 17, 9 mm | Press reports of 9 mm Glocks. No official NSW statement of the exact model was found |
| Lithgow ACAR | [NSW Government](https://www.nsw.gov.au/ministerial-releases/armed-response-command-operational-from-today), [Defence Connect](https://www.defenceconnect.com.au/industry/18974-nsw-polices-new-armed-response-command-to-carry-australian-combat-assault-rifles). The red dot sight is assumed |
| Colt M4 | [NSW Police document release](https://www.police.nsw.gov.au/__data/assets/pdf_file/0007/665008/2019-5214_Information_relating_to_the_purchase_and_use_of_assault_rifles_by_the_NSW_Police_Force.pdf) |
| BMW 530d, Highway Patrol | [Drive](https://www.drive.com.au/news/bmw-530d-nsw-highway-patrol/) |
| BMW X5 xDrive40i, Highway Patrol | [Drive](https://www.drive.com.au/news/bmw-x5-nsw-police-highway-patrol/), [CarExpert](https://www.carexpert.com.au/car-news/petrol-bmw-suvs-to-patrol-new-south-wales-highways) |
| Hyundai Sonata, general duties | [Drive, 2024](https://www.drive.com.au/caradvice/every-australian-police-car-being-used-in-2024/) |
| Blue and white chequered band | [NSW Police branding policy](https://www.police.nsw.gov.au/__data/assets/pdf_file/0006/787632/Corporate_Branding_Policy_and_Standards_-_December_2021_FINAL.pdf). Exact decal placement is approximate and the crest is left out on purpose |
| Pursuit rules (call it in, risk versus need, supervisor can terminate, spikes) | [Coroner's findings](https://coroners.nsw.gov.au/content/dam/dcj/ctsd/coronerscourt/documents/findings/2018/RICHARDSON%20Geoffrey%20-%20Findings%20-%20redacted.pdf), [legal summary](https://www.sydneyfamilycriminaldefencelawyers.com.au/police-pursuit-policies-nsws-approach-to-public-safety/) |

Invented for the game: the qualification course and pass mark, the risk meter's numbers, the road and town, radio wording, some torque and mass figures.

## Evidence locker
On the menu press Up Up Down Down Left Right Left Right B A. It adds three unscored joke weapons and leaves the serious ones alone.

## Graphics pipeline

- Every car is a scripted Blender body. The livery was drawn by eye from photographs of real cars; no photograph is used in the game: [BMW 530d CLM221](https://commons.wikimedia.org/wiki/File:NSW_Police_-_Highway_Patrol;_BMW_530d_(CLM221).jpg), [530d](https://commons.wikimedia.org/wiki/File:NSW_Police_Car.jpg), [BMW X5](https://commons.wikimedia.org/wiki/File:NSW_Police_BMW_X5_xDrive.jpg). The Sonata's livery is a best guess, no usable photo was found. The crest is a stand-in, not the real badge.
- In the world a car is one 256x256 texture and a display list: about 310 quads close up, 90 far away. The car picker shows 32 ray-traced frames, LZ compressed.
- Textures are loaded per place (range, open lane and car park, road, car picker), so each one can use most of the 384 KB of texture memory.
- Distance haze is the DS's hardware fog; sky, hills and cloud are a panorama that turns with the car's heading.
