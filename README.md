# DigitDuel

A small C++/SDL2 game with two learners. A neural network reads your handwriting
while you are still drawing. An agent learns to draw digits by trial and error,
and then plays with you: it draws, and you try to name the digit before the
network does.

Both are written from scratch, without any machine learning library. A trained
network is included, so you can play right away. The agent learns on your
computer, in seconds.

![Practice: the colours show which parts of the drawing speak for a 7](docs/images/practice.png)

## Modes

### Practice: how the model reads

Draw a digit and watch the model guess live. Next to your drawing you see the
28 × 28 pixels the model really looks at, and how likely it thinks each digit
is. The colours explain its guess: blue parts speak for the digit, orange parts
against it. Click a bar or press a number key to ask about another digit, for
example "why isn't this a 1?".

### Training: how the agent learns to draw

![Training: ten digits, learned from random scribbles](docs/images/training.png)

The agent starts with random scribbles. Nobody ever shows it a digit. It only
gets points for what it tries:

- **Model reads it:** more points, the surer the model is
- **Ink:** every bit of ink costs something, so drawings become simpler. You
  choose the price
- **Your opinion:** drawings you can read give points, rejected ones cost them

Your opinion matters, because the model is easy to fool. Sometimes it is sure of
a 5 where people only see a bent line. If you say "No", the agent starts again
and looks for another shape. If you like one of its attempts, it goes on from
there. What it has learned is kept when you close the game. The Info button
explains all this in the game, too.

### Duel: you against the model

![Duel: the agent draws, you and the model race](docs/images/duel.png)

1. The agent draws a secret digit, the way it has learned in Training.
2. Press the right number key before the model names the digit.
3. After a wrong guess you are out for the round, and so is the model.

First to 5 points wins. The bar shows how sure the model is, but not of which
digit. Three levels decide how sure it has to be before it speaks up.

The agent is on your side and keeps learning. It gets a reward whenever you are
faster than the model, and finds out whether it should start its drawings at the
top, at the bottom or in the middle. It needs a few duels for that. If a drawing
is hopeless, press "Unreadable!" and it learns another one.

### Mistakes: what the model gets wrong

![Mistakes: the digits the model confuses, with the images](docs/images/mistakes.png)

Every digit of the official test set the model got wrong, sorted by what it
was and what the model took it for.

## Controls

| Key | Action |
|---|---|
| Mouse, pen or touch | Draw |
| `0`–`9` | Duel: guess. Practice: ask about a digit. Training: pick a digit |
| `C` | Clear the paper (Practice) |
| `Z` | Undo the last stroke (Practice) |
| `Space` | Start or pause learning (Training), next round (Duel) |
| `Y` / `N` | I can read it / I can't (Training) |
| `I` | Explain the page (Training) |
| `R` | Unreadable (Duel), forget everything (Training, press twice) |
| Arrow keys | Choose a digit (Training), move through the table (Mistakes) |
| `Esc` | Back to the menu, quit |

## Build and run

Requires CMake, a C++17 compiler, SDL2 (2.0.18 or newer), SDL2_ttf and the
DejaVu fonts. On Debian / Ubuntu / Pop!_OS:

```bash
sudo apt install cmake g++ pkg-config libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core
```

Then:

```bash
cmake -S . -B build
cmake --build build -j
./build/digitduel
```

## How it works

### The network

A convolutional network with 83,018 weights:

| Layer | Result |
|---|---|
| Image | 28 × 28 pixels |
| 16 filters of 5 × 5, then only the strongest of every 2 × 2 values | 16 × 12 × 12 |
| 32 filters of 3 × 3, then only the strongest of every 2 × 2 values | 32 × 5 × 5 |
| 96 neurons | 96 |
| 10 digits | a probability for each |

Reading one drawing takes about 0.1 ms.

### Reading unfinished digits

The training data, MNIST, only holds finished digits as images. But the game
needs a model that knows what half a digit could become. So the trainer

1. thins every image to a line and follows it like a pen would,
2. redraws these strokes, a little different each time, and often stops early,
3. uses the same code for this as the game uses for your drawing.

A fifth of the samples come from hand-made strokes instead. MNIST was collected
in the USA, where hardly anyone writes a 1 with a long upstroke or crosses a 7.

The network also gets one extra input: whether the pen is resting. A plain line
is a 1 once it is finished, but until then it could become a 4 or a 7. In
training, this input cut the wrong answers on the test set from 2.1% to 0.6%.

### Learning to draw

The agent describes a drawing with 21 numbers: the corner points of two pen
strokes, and whether it uses the second one. It improves them with an evolution
strategy, a simple kind of reinforcement learning:

1. It makes 64 attempts, all a little different from its current drawing.
2. Each one is bent and slanted four times, and the model reads all four. So
   drawings that only work by a lucky pixel don't get far.
3. The current drawing moves towards the 16 best attempts. If they are far
   apart, the next attempts may differ more; if they are close together, less.

In 600 test runs of 60 rounds each, the model read the final drawing correctly
every time. Whether a person can read it is another matter. The whole thing is
an autoencoder the other way round: a digit becomes a drawing and then a digit
again, and the code in the middle is something you can look at.

In a duel, the agent has only three choices and one reward, so it counts how
often each of them worked. It usually picks the best one, but also tries those it
knows little about. This is known as a multi-armed bandit.

### Explaining a guess

The game rubs out one small patch of ink after another and asks the model
again. If it gets less sure of the digit, that patch spoke for it.

### Results

60 of the 10,000 MNIST test digits are read wrong (99.4% right). The model never
saw them in training. The same digits, drawn stroke by stroke:

| The model guesses when it is | Right | Ink it needs | Never that sure |
|---|---|---|---|
| 80% sure | 82% | 49% | 3% |
| 90% sure | 92% | 58% | 8% |
| 98% sure | 98% | 73% | 25% |

So "90% sure" really means right about 9 times out of 10. The order of the
strokes is a guess here, since MNIST doesn't record it.

## Training it yourself

Only the network needs this, not the agent. Download MNIST (about 11.6 MB) and train. This takes about 6 minutes on 12
cores and overwrites the files in `assets/`:

```bash
tools/get-data.sh
```

```bash
./build/train_digits
```

The folders for the data and the results and the number of rounds are optional:
`train_digits data assets 60`. After changing the layers in
`src/model/network.cpp`, the model has to be trained again.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

Checks the slopes used for learning against measured ones, that training works
and is repeatable, how drawings are turned into images, how strokes are traced,
the trained model, whether the agent learns to draw and listens to your opinion,
damaged files, and the rules of the duel. This takes about half a minute. MNIST
isn't needed.

## Project layout

| Path | Contents |
|---|---|
| `src/model/network.*` | The network: reading and learning |
| `src/model/ink.*` | Pen strokes and how they become a small image |
| `src/model/tracing.*` | From an image back to pen strokes |
| `src/model/handwriting.*` | Hand-made variants of each digit |
| `src/model/samples.*`, `trainer.*` | Training samples and the training itself |
| `src/model/reader.*` | What the game asks: guess and explanation |
| `src/model/mistakes.*`, `mnist.*` | Test results and the MNIST files |
| `src/agent/artist.*` | Learns to draw one digit |
| `src/agent/studio.*` | Lets all ten learn in the background and keeps the results |
| `src/agent/tactics.*`, `pen.*` | What the agent learns in duels, and its pen |
| `src/game/` | Rules of the duel, no graphics |
| `src/ui/` | Window, drawing code and one class per screen |
| `assets/` | The trained model and its mistakes |
| `tools/` | Training program and data download |
| `tests/` | Tests run by ctest |

## Credits

Training data: [MNIST](http://yann.lecun.com/exdb/mnist/) by Yann
LeCun, Corinna Cortes and Christopher J.C. Burges. The images on the Mistakes
page come from its test set.

## License

DigitDuel is free software, licensed under the
[GNU General Public License v3.0](LICENSE). You may use, change and share it;
if you distribute a program based on it, that program must also be released
under the GPLv3 with its source code.
