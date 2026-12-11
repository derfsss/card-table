# Cribbage

Source: six-card Cribbage as described on pagat.com
(<https://www.pagat.com/adders/crib6.html>), with its three-player game and
the options below. Card Table's own wording.

## Players and cards

Two players, or three. One standard 52-card pack. Aces are low. For adding
up, an ace counts 1, 2 to 10 their number, and jack, queen and king 10 each.

Scores are kept on a board: one track of 121 holes per player, with two
pegs. The front peg shows the score; the back peg shows the score before the
last points, so everyone can see what was just scored.

## Aim

To be first to reach **121** points. The game ends **the moment** someone
reaches it: in the middle of the play, during the count, or when the
starter is turned.

## The deal

The players cut for the first deal: the lower card deals (ace low). Equal
cards, including any two ten-cards, cut again. After that the deal passes
to the left (with two players, it alternates).

- **Two players:** six cards each. Each puts **two** cards face down into
  the **crib**.
- **Three players:** five cards each, and one card dealt straight to the
  crib. Each puts **one** card into the crib.

Either way every player keeps four cards and the crib has four. The crib
belongs to the dealer: it is counted for them at the end of the hand.

## The starter

The player to the dealer's left cuts the pack and the dealer turns up the
top card of the cut: the **starter**. It counts as a fifth card in every
hand and in the crib. If it is a jack, the dealer pegs 2 at once, **two for
his heels**.

## The play (pegging)

The player to the dealer's left leads. In turn, each player lays a card
face up in front of them and says the running **count**: the total of all
the cards played so far in this series. The count may not go past 31.

Points in the play, for the card just played:

| What | Points |
|---|---|
| The count makes **15** | 2 |
| The count makes **31** | 2 |
| A **pair**: same rank as the card before | 2 |
| A **pair royal**: three alike in a row | 6 |
| A **double pair royal**: four alike in a row | 12 |
| A **run** of three or more: the last cards played are consecutive ranks, in any order | 1 a card |

Pairs go by rank, not value: a 10 and a jack are not a pair. Runs and pairs
count only among the cards of the current series, and a run must be made
by the cards played last, with nothing else between them.

**Go:** a player who can't play without passing 31 says **Go**. The others
carry on as long as they can. When nobody can play, the player who played
the last card pegs **1 for the go**; if they reached exactly 31 they get
the 2 for 31 instead (never both). The count then starts again from 0;
the next player after the one who played last leads. The very last card of
the play scores **1 for the last card** (or 2 if it makes 31). You must
play if you can.

## The show

After the play everyone takes back their cards and counts them, with the
starter as a fifth card, in this order: the player to the dealer's left
first, then round to the dealer, then the dealer's crib. As the game ends
the moment someone reaches 121, the order matters.

| What | Points |
|---|---|
| Each combination of cards adding to **15** | 2 |
| Each **pair** (three alike: 6, four alike: 12) | 2 |
| Each **run** of three or more (a double run of three is 8, and so on) | 1 a card |
| **Flush**: all four hand cards of one suit | 4 (5 if the starter matches) |
| **His nob**: the jack of the starter's suit in the hand | 1 |

In the crib a flush counts only if all four crib cards **and** the starter
are one suit (5 points). The highest hand is 29 (three fives and the jack
of the fourth five's suit, with that five as starter); nobody can score 19,
25, 26 or 27.

## End of the game

The first to reach the target wins at once. With two players in a game of
121, the loser is **skunked** if they did not reach 91, and **double
skunked** below 61; Card Table says so in the result but plays a single
game (pagat lists skunks as ways of scoring stakes).

## Options (chosen before the game)

Every option can be changed on the game's set-up screen, where each one has
a one-line explanation. **Reset to standard rules** puts them all back to
the defaults below.

| Option | Choices (default first) | Effect |
|---|---|---|
| Game length | **121**, 61 | The score that wins; 61 is the short game (once round the board) |
| Muggins | **off**, on | You count your own hand and crib and claim the total. Points you overlook, or claim too many, go to your opponent |

## Departures from pagat.com

- **Muggins** covers the show only. With it on, you set your claim with
  buttons and press **Claim**. If you claim less than the true count, the
  points you missed go to the next player (with two players, your
  opponent) at once: nobody has to call "muggins". pagat doesn't say what
  happens to an over-claim; Card Table gives you the true count and the
  points you claimed too many to the same player, so guessing high doesn't
  pay. Points in the play are always counted for you.
- With muggins off, all counting (the play and the show) is done for you.
- **The cut:** the dealer's turn-up is chosen at random from the pack, as
  a cut would be.
- **Three players:** after a series ends, the next player after the one
  who played the last card leads the new count.

## Playing in Card Table

- **The board** is drawn above the table, one track per player, with a
  mark every 5 holes.
- **Discarding:** click two cards (one with three players) and press
  **To the crib**.
- **The cut:** click the pack or press **Cut**.
- **The play:** click a card to play it. Cards that would pass 31 are
  greyed. When none fits, press **Go**. The cards of the current count are
  shown in the middle; what each player has played stays in front of them.
- **The show:** each count is written in the log and in the summary at the
  end of the hand, item by item: the fifteens (with the ranks that make
  them), pairs, runs, flush and nob. The summary shows each hand and the
  crib as cards.
- A player who pegs out with points to spare is shown at the target (121
  or 61), as on the board.
- The sidebar shows the dealer, the starter, the count and the scores.

## Computer players

- **Beginner** keeps the four cards that score best on their own (or, now
  and then, throws any two), and in the play takes points when it sees
  them but often plays a card at random. With muggins on it sometimes
  overlooks a fifteen.
- **Normal** weighs the crib too (good cards into its own crib, poor ones
  into yours), and in the play takes points while avoiding counts of 5
  and 21 and leading fives.
- **Expert** works out the average value of each way of discarding over
  every possible starter, and in the play looks ahead to the end of the
  hand over several guesses at the unseen cards.
