# Insert Beat: game design

Insert Beat is a card battle in a 90s arcade at night, where the music is part
of the fight. It is a free public sample with open code that shows
[Rakit UI](https://github.com/rakithq/rakit-ui) and
[Rakit Audio](https://github.com/rakithq/rakit-audio) together. One game takes
about 10 minutes.

You are the night cleaner. Behind a machine you find a pack of old cards, and
then the lights go on.

- You fight three machines: a claw machine, a dance machine and the oldest
  machine in the hall.
- The music never stops, and you have as much time as you want. A card that you
  play on the beat is stronger.
- It is fair: a player who never hits the beat can still win.

The numbers in this document are a start. Health, damage, tokens and points can
change after tests with real players.

## A fight

The player has 50 health. A turn has these steps:

1. The enemy shows its next action.
2. You draw 5 cards and get 3 energy.
3. You play cards. Each card costs from 0 to 3 energy.
4. You end the turn, and the cards in your hand go away.
5. The enemy acts on the beat. You only watch and listen.

Block stops damage in the next action of the enemy, and then it is gone. The block of
an enemy works in the same way: it stops damage in your next turn, and then it is
gone. When no cards are left to draw, the used cards are mixed again.

You can hold at most 10 cards. When your hand is full, you draw no more, and the
cards stay where they are.

### The beat

- The battle music has 120 beats per minute, so one beat is 0.5 seconds.
- You choose a card with no time limit. Only the last press, which plays the
  card, is compared with the beat.
- The press is on the beat when it is at most 0.1 seconds early or late.
- Each card has its own bonus for the beat, and the bonus is in the text of the
  card.
- The settings have three levels: normal, wide (0.16 seconds) and always on the
  beat. With the last one, each card gets its bonus, also with no sound.

### Overdrive

Four lamps count the cards on the beat in a row, also from one turn to the next.
Each lamp adds instruments to the music. The fourth card is an **overdrive**: its
bonus counts twice, and the lamps start again. A card that misses the beat turns
all lamps off.

## The three enemies

Each enemy has one clear trick and repeats its actions in a fixed order.

| Enemy | Health | Actions in order | Trick |
| --- | --- | --- | --- |
| Claw machine | 50 | 7 damage; 5 damage and a grab; 9 damage | The grab takes one random card from your next hand, also when you block all the damage. You get it back one turn later, as an extra card. |
| Dance machine | 70 | 10 damage; block 8; 6 damage, 2 times | It lights two of four arrows. Only those two beats of the bar give the bonus in this turn. |
| The oldest machine | 100 | 10 damage; 5 damage, 2 times; block 10; 15 damage | At half health it wakes up. The music changes to its second part, and each hit does 3 more damage. |

## The 20 cards

You start with 10 cards: 5 Quick jab, 4 Coin shield and 1 Metronome. The other
17 cards come from fights and from the prize counter.

### Attack (8)

| Card | Energy | Effect | On the beat |
| --- | --- | --- | --- |
| Quick jab | 1 | 6 damage | +3 damage |
| Button mash | 1 | 2 damage, 3 times | +1 time |
| Double tap | 1 | 4 damage, 2 times | +1 damage each time |
| Combo starter | 1 | 5 damage | Draw 1 card |
| Token toss | 0 | 4 damage | +3 damage |
| Heavy kick | 2 | 13 damage | +6 damage |
| Laser | 2 | 10 damage, goes through block | +4 damage |
| Final round | 3 | 20 damage | +10 damage |

### Defence (5)

| Card | Energy | Effect | On the beat |
| --- | --- | --- | --- |
| Coin shield | 1 | Block 5 | +3 block |
| Side step | 0 | Block 3 | +2 block |
| Screen saver | 1 | Block 6 | Draw 1 card |
| Tilt guard | 2 | Block 12 | +5 block |
| Extra life | 1 | Get 4 health, once in a fight | +3 health |

### Rhythm (4)

| Card | Energy | Effect | On the beat |
| --- | --- | --- | --- |
| Metronome | 0 | The next card counts as on the beat | Draw 1 card |
| Drum fill | 1 | Draw 2 cards | +1 energy |
| Remix | 1 | Change all cards in your hand for new ones | Draw 1 more |
| Hold the note | 1 | A miss does not turn off the lamps in this turn | Block 4 |

### Power (3)

A power card works from the moment after you play it until the end of the fight. Two
cards of the same kind add up.

| Card | Energy | Effect | On the beat |
| --- | --- | --- | --- |
| High score | 2 | Your attacks do 2 more damage | +1 damage |
| Bass boost | 2 | Each card on the beat also does 2 damage | +1 damage |
| Neon glow | 1 | Block 2 at the start of each turn | +1 block |

### How the cards work together

- **Order:** a card first does its hits, and then all its other effects. When the
  enemy has no health left, nothing more happens.
- **Overdrive** counts each kind of bonus twice. Button mash then hits 5 times, Combo
  starter draws 2 cards, and Drum fill gives 2 energy.
- **High score** adds its damage to each hit of an attack, so Button mash does
  4 damage, 3 times.
- **Bass boost** adds one more hit after the hits of each card on the beat, also when
  the card is no attack. High score and an overdrive do not change this hit.
- **Block of an enemy** stops the hits one after another. Laser goes through it and
  leaves it as it is.
- **Neon glow** gives its first block at the start of your next turn.
- **Extra life** and the power cards leave the fight after you play them. Your health
  never goes over 50.
- **Remix** changes all other cards in your hand for the same number of new cards. The
  old cards come back only when no other card is left to draw. No card draws itself.
- **Hold the note** also works for its own miss. A miss lights no lamp.
- **Drum fill** can give you more than 3 energy, only for this turn.

### Check of the numbers

A small simulation played 3,000 games for each type of player with these
numbers. It chooses cards with simple rules, so a test with real players must
confirm it.

| Cards on the beat | Games won with no "Continue?" | Average turns in a game | Overdrives in a game |
| --- | --- | --- | --- |
| Never | 56% | 21 | 0 |
| 40% (random presses) | 83% | 17 | 0.5 |
| 70% | 97% | 14 | 2.6 |
| 95% | 99.6% | 12 | 5.1 |

All simulated games reached the end. A player who never hits the beat needed at
most 3 "Continue?" screens.

The tests of the rules also play many single fights with each new card and check
these promises: with each new card, a player who never hits the beat wins against the
claw machine. With the start pack, a player who hits the beat more often needs fewer
turns and keeps more health.

## From fight to fight

The way is a straight line, with a few short lines of story between the parts:

1. Claw machine
2. Choose 1 of 3 new cards, then go to the prize counter
3. Dance machine
4. Choose 1 of 3 new cards, then go to the prize counter
5. The oldest machine
6. End screen with your score

Your health goes with you from fight to fight. After each fight, you get 10
health back.

### Prize counter

A fight gives 15 tokens, and each overdrive gives 1 more, up to 5. The counter
sells three things:

| Prize | Tokens |
| --- | --- |
| 1 of 3 cards | 8 |
| 12 health | 6 |
| Take one card out of your pack | 5 |

### When you lose

The "Continue?" screen counts down from 9 to 0 on the beat. The countdown is only
for show: at 0 it waits for you. When you continue, the same fight starts again
with the same cards and full health. The enemy has 10% less health for each time
that you continue in this fight, so nobody gets stuck.

### Score

| What | Points |
| --- | --- |
| Each enemy | 1,000 |
| Each card on the beat | 10 |
| Each overdrive | 100 |
| Each health point left at the end | 20 |
| Each "Continue?" | -500 |

## Look, music and sounds

### Look

- Everything is made from HTML and CSS shapes with neon light, with no image
  files. The colours are dark purple, pink, turquoise and yellow.
- The objects are from the 90s: arcade machines, tokens, a carpet with small
  coloured shapes.
- The fonts are Chakra Petch for text and Monoton for signs. Both are in Google
  Fonts with the open OFL licence.
- The lights pulse on the beat, the machines bounce a little, and marks run to a
  ring that shows the beat.
- The lights pulse 2 times in one second. This is below the limit of
  [three flashes in one second](https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html)
  in the web accessibility rules. The settings can turn all of this movement
  off.

### Music

One main melody runs through the whole game. The score is made in code, with CC0
samples and synth sounds.

| Part | Where |
| --- | --- |
| Calm version | Title, card choice and prize counter |
| Drum fill, one bar | Before each fight |
| Battle, with one lead instrument for each enemy | The three fights |
| Second battle part | The oldest machine, from half health |
| Win and lose endings, a few bars | End of a fight |

The battle has four layers. The lamps turn them on: drums, bass and chords always
play, then come chord strokes, the lead tune and the overdrive layer.

### Sounds

Each card has two sounds. A short click comes at once, and the hit comes on the
next quarter of a beat, at most 0.125 seconds later. The damage number shows
together with the hit. The music gets quieter for an overdrive and for a big hit
of the enemy.

All recordings are CC0, for example coins, buttons and the noise of a real
arcade. A file in the repository lists each sound with its author and link.

## Screens, controls and languages

| Screen | What it shows |
| --- | --- |
| Title | Play, settings, quit, and your best score |
| Fight | The enemy, its next action, the beat, your cards, energy and lamps |
| Choose a card | 3 cards, or skip |
| Prize counter | Cards, health and "take a card out", with prices |
| Your cards | All cards of your pack, in a grid that scrolls |
| Settings | Volumes, sound delay, beat level, movement, language, full screen |
| Continue? | The countdown on the beat |
| End | Your score, your best score and the credits |

- **First start:** the game asks you to press a button on the beat 16 times. It
  then knows the sound delay of your computer. You can skip this and do it later
  in the settings. When the presses do not agree with each other, the game keeps the
  old delay and tells you so.
- **Controls:** all screens work with the mouse, with the keyboard and with a
  gamepad. You choose a card first and then play it with a second press.
- **Languages:** English and Indonesian. The language changes at once, also in
  the middle of a fight.
- **Saved on the computer:** only the settings and the best score.

## Technology

The game is a C++ program with SDL3 for Windows and Linux. It uses only released
versions of the two libraries, and only their public C API, as any other game
would.

- **Licences:** the code has the zlib licence, and our own music and look are
  CC0.
- **Rules apart from the screen:** the rules of the fight know nothing about
  SDL3, the UI or the audio. So tests can play whole fights very fast.
- **Cards and enemies are tables** in the code. Texts are in one simple file for
  each language.
- **No general engine code.** If the game needs something that other games need
  too, it belongs in one of the libraries.

### When you play a card

1. SDL3 reports the press with its exact time.
2. Rakit Audio tells which beat you heard at that time.
3. The rules calculate the damage, the block and the lamps.
4. The click sound plays at once. Rakit Audio starts the hit exactly on the beat.
5. Rakit UI shows the new values, and the card fades as one picture.

### Library features that the game shows

| Library | Features |
| --- | --- |
| Rakit UI 0.5.0 | Grid, animations, shadows and gradients, data binding, gamepad focus, sound names, two languages, hot reload, the fade of a whole card as one picture, a call at the press of a button |
| Rakit Audio 0.4.0 | Sound events, a mix with quieter music (ducking), reverb, pause and stop with a fade, music sections, layers, the beat that you hear, hits on the beat |

## Not in the first version

- Saving in the middle of a game
- A map with different ways
- More than three enemies
- Online scores
- Versions for phones, for the browser and for macOS
- An announcer voice
- Moving a card with the mouse held down
