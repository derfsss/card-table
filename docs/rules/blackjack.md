# Blackjack

Also called Twenty-One. Source: the casino game as described on pagat.com
(<https://www.pagat.com/banking/blackjack.html>), with the options below.
Card Table's own wording.

## Players and cards

1 to 5 players, each playing alone against the **dealer**, who is run by
the program and is not a seat. The players don't play against each other.
The cards come from a **shoe** of six standard 52-card packs shuffled
together (one, two, four or eight as an option).

Number cards count their number, Jacks, Queens and Kings count 10, and an
Ace counts 1 or 11, whichever is better. A hand with an Ace counted as 11
is **soft** (a soft 17 is, for example, Ace and Six); otherwise it is
**hard**.

Everyone starts with 1000 chips.

## Deal

Each round starts with the bets. Every player chooses a bet of 10, 20,
50, 100, 200 or 500 chips (no more than they have) at the same time, and
nobody sees another player's bet until the cards are dealt.

The dealer then deals one card face up to each player in turn and one
face up to the dealer; then a second card face up to each player, and a
second card face down to the dealer (the **hole card**).

When the shoe is down to its last quarter (the cut card), all the cards
are shuffled together before the next deal.

## Insurance

When the dealer's face-up card is an Ace, each player may take
**insurance**: a side bet of half their bet that the dealer has a
blackjack. Insurance pays 2 to 1.

## Blackjacks

An Ace and a ten-point card as a player's first two cards is a
**blackjack** (a natural). When the dealer's up card is an Ace or a
ten-point card, the dealer looks at the hole card at once:

- if the dealer has a blackjack, it is shown and the round ends: every
  player loses their bet, except a player who also has a blackjack, who
  gets the bet back (a push);
- otherwise, any player's blackjack is paid 3 to 2 at once, and play goes
  on.

## Play

The players play their hands in turn, in seat order. On your turn you
may:

- **Hit:** take another card. You may hit as often as you like.
- **Stand:** take no more cards.
- **Double:** with your first two cards only, double your bet and take
  exactly one more card.
- **Split:** with two cards of the same rank, put out a second bet equal to
  the first and split them into two hands. Each gets a second card and is
  played on its own. Pairs may be split again, up to four hands. Split
  Aces get one card each and no more, and can't be split again. A 21 on a
  split hand is not a blackjack.

A hand that goes over 21 is **bust** and loses at once, whatever the dealer
does. A hand that reaches 21 needs no more cards.

When every player has finished, the dealer turns up the hole card and must
draw cards while the total is 16 or less, and stand on 17 or more
(including a soft 17, unless the option says the dealer hits soft 17). The
dealer has no choices. If every hand has already bust or been paid, the
dealer draws nothing.

## Scoring

Each hand still in play is compared with the dealer's:

| Result | Payment |
|---|---|
| Player's blackjack (dealer has none) | 3 to 2 |
| Dealer busts, or player is closer to 21 | 1 to 1 |
| Equal totals | the bet is returned (push) |
| Player busts, or dealer is closer to 21 | the bet is lost |
| Insurance, dealer has blackjack | 2 to 1 |

A player with fewer than 10 chips can't bet and is out. The game ends after
the set number of rounds (10 by default), or when every player is out. The
player with the most chips wins; players who went out are placed by when
they went out.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Packs in the shoe | **Six**, one, two, four, eight | How many packs are shuffled together |
| Soft 17 | **Dealer stands**, dealer hits | What the dealer does with a soft 17 |
| Insurance | **Offered**, not offered | The side bet when the dealer shows an Ace |
| Game length | **10 rounds**, 5, 20, 50 | How many rounds are played |
| Double after splitting | **Allowed**, not allowed | Whether a hand made by splitting may be doubled |

## Departures from pagat.com

- **Bets** are fixed amounts (10 to 500), as buttons; pagat leaves the
  table limits to the casino.
- **Secret bets:** in a casino the bets lie on the table for all to see;
  in Card Table everyone chooses at the same time, and the bets are shown
  when the cards are dealt.
- **Splitting** needs two cards of the same rank (two Kings, not a King and
  a Queen), as in many casinos.
- **Surrender** and side bets other than insurance are not offered.
- **Even money:** a player with a blackjack facing a dealer's Ace may take
  insurance, which comes to the same thing.
- **The game:** a casino has no end; Card Table plays a set number of
  rounds and ranks the players by their chips.

## Playing in Card Table

- **Betting:** press a **Bet** button to choose your bet (you may change it
  by pressing another), then **Deal**. When everyone has pressed Deal, the
  cards come out.
- **Your turn:** press **Hit**, **Stand**, **Double** or **Split**.
  Buttons you can't use now are greyed out. With split hands, the hand you
  are playing is highlighted, and each hand's total and bet are shown above
  it.
- **Insurance:** when the dealer shows an Ace, press **Insure** or **No
  insurance**.
- Your chips are on your name plate; everyone's chips, the round and the
  rules are in the box at the top left. At the end of each round a summary
  shows every hand's result.

## Computer players

- **Beginner** bets at random, plays like the dealer (hits below 17) with
  the odd whim, and takes insurance at random.
- **Normal** bets a twentieth of its chips and plays **basic strategy**:
  the best play for each total against each dealer card, including when to
  double and split. It never takes insurance.
- **Expert** plays basic strategy too, and also **counts cards** (the
  Hi-Lo count of every card seen since the shuffle). It raises its bet when
  the count says the shoe is rich in tens and Aces, takes insurance only
  when that is worth it, and changes the plays the count says to change
  (standing on 16 against a ten, doubling 10 against a ten, and so on).
