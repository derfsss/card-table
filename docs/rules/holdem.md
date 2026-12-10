# Texas Hold'em

Source: Texas Hold'em as described on pagat.com
(<https://www.pagat.com/poker/variants/texasholdem.html>), with the
general poker rules there (<https://www.pagat.com/poker/rules/>) for hand
ranks, betting and side pots, and the options below. Card Table's own
wording.

## Players and cards

2 to 8 players, each for themselves, with a standard 52-card pack. Every
player starts with the same number of chips (1000 by default). Chips are
whole numbers.

Poker hands rank, from high to low (Aces are high, but also low in the
straight A-2-3-4-5):

| Hand | Example |
|---|---|
| Straight flush (Ace high: royal flush) | 9 8 7 6 5 of Hearts |
| Four of a kind | four Sixes |
| Full house: three of a kind and a pair | three Kings and two Fives |
| Flush: five cards of one suit | five Clubs |
| Straight: five cards in sequence | 10 9 8 7 6 of mixed suits |
| Three of a kind | three Nines |
| Two pair | two Jacks and two Fours |
| One pair | two Aces |
| High card | none of the above |

Between hands of the same kind the higher ranks win, card by card (for a
full house the three of a kind first; for a pair the pair, then the
others). Suits never break ties: equal hands share the pot.

## Deal

The **dealer button** moves one seat to the left each hand. The player to
its left puts in the **small blind** (10) and the next player the **big
blind** (20). With two players the dealer puts in the small blind. A player
with fewer chips than a blind puts in all they have.

Each player is dealt two cards face down, the **hole cards**. Five shared
cards are dealt face up in the middle later: three at once (the **flop**),
then one (the **turn**), then one more (the **river**).

## Play

There are four rounds of betting: after the hole cards, after the flop,
after the turn and after the river. Before the flop the player left of the
big blind acts first (with two players, the dealer); after it, the first
player still in to the dealer's left.

On your turn you may:

- **fold:** give up the hand and everything you have put in;
- **check:** bet nothing, when nobody has bet in this round;
- **call:** put in enough to match the highest bet in this round;
- **bet or raise:** put in more than that.

By default this is **no limit**: a bet is at least the big blind, and a
raise must be at least as big as the last bet or raise in this round, up
to all your chips. Two other ways of betting are options:

- **Pot limit:** as no limit, but a bet or raise may be at most the pot,
  counting the call first (raise to: the bet to call plus the whole pot
  after calling).
- **Fixed limit:** every bet and raise is a set amount: the big blind
  (20) before the flop and on it, twice that (40) on the turn and the
  river. A round has at most a bet and three raises (the big blind counts
  as the bet before the flop).
 A player may always go **all in** with every chip they have, even
if that is less than a full raise or a full call. An all-in raise smaller
than a full raise does not let players who have already acted raise again:
they may only call or fold.

The round ends when every player still in has either matched the highest
bet or is all in, and everyone has had a turn. If everyone but one folds,
that player wins the pot at once without showing their cards.

## Showdown

After the last round, the players still in show their hole cards. Each
makes the best five-card hand from their two cards and the five shared
cards; the best hand wins the pot.

**Side pots:** a player who is all in can win only as much from each other
player as they put in. The chips are split into a main pot, which every
player still in can win, and side pots for the players who put in more.
Each pot goes to the best hand among the players who are in it. A tied pot
is shared; an odd chip goes to the first winner to the dealer's left.

## End of the game

A player with no chips left is out. The game ends when one player has all
the chips, or after a set number of hands (an option). The most chips
wins; players who went out are placed by when they went out (if two go
out in the same hand, the one who started it with fewer chips is placed
lower).

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Blinds | **Fixed** (10 and 20), double every 10 hands, double every 5 hands | Rising blinds, as in a tournament |
| Game length | **Until one player has all the chips**, 20 hands, 50 hands, 100 hands | When the game ends |
| Starting chips | **1000**, 2000, 500 | Everyone's chips at the start |
| Betting | **No limit**, pot limit, fixed limit | How much may be bet (see Play) |

## Departures from pagat.com

- **Folding** is only offered when there is something to call; when you
  could check, folding would gain nothing.
- **Showing cards:** at the showdown every player still in shows their
  cards; nobody gives up a hand unseen.
- **Bets** are made with buttons for a minimum raise, half the pot, the
  pot and all in (see below), not any amount at all.
- **Short all-in raises:** in fixed limit too, only a full raise lets
  players who have already acted raise again.
- **Dead button and missed blinds:** when a player goes out, the button
  simply moves to the next player who still has chips.

## Playing in Card Table

- **Your hole cards** are at the bottom; the shared cards are in the
  middle, with the pot above them.
- **On your turn** press **Fold**, **Check** or **Call**, or one of the
  bet buttons: **Bet** or **Min raise** (the smallest allowed), **Half
  pot** and **Pot** (a raise of half or all of the pot, counting your
  call), and **All in**. Each button shows the total your bet will come
  to. In pot limit the largest button is the pot; in fixed limit there is
  one **Bet** or **Raise** button for the set amount.
- The **name plates** show each player's chips, their bet in this round,
  the dealer (D) and the blinds (SB, BB), and who has folded or is all in.
- The box at the top left shows the hand number, the blinds, the pot and
  any side pots, and the last hand's result. At the end of each hand a
  summary shows the cards and who won what.

## Computer players

- **Beginner** plays its own cards only: it calls with any pair or a
  decent start, folds to big bets with nothing, and raises now and then on
  a whim.
- **Normal** uses a chart of starting hands (the Chen score), then judges
  its made hand and its draws against the price of a call, betting its
  strong hands.
- **Expert** works out its chance of winning by dealing out the unknown
  cards a few hundred times at random (a Monte Carlo count, in whole
  numbers). It reads the betting: a player who raised before the flop is
  dealt only good starting hands in these trials, one who called only fair
  ones, and one who bet after the flop a card that pairs the board. It
  compares its chance with the price of a call, sizes its bets by
  strength, slows down now and then with a strong hand, and bluffs now and
  then against one or two players.
