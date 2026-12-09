# Crazy Eights

Source: the basic game as described on pagat.com
(<https://www.pagat.com/eights/crazy8s.html>), with the options below.
Card Table's own wording. **Derf's Choice** is a house variation, described
in its own section below.

## Players and cards

2 to 6 players, each for themselves, with a standard 52-card deck.

## Deal

The deal passes to the left after each hand. Each player gets five cards
(seven each with two players). The rest of the pack is the face-down
**stock**, and its top card is turned up to start the **discard pile**.
If that card is an eight, the dealer counts as having played it and
names the suit to be played.

## Play

The player to the dealer's left starts, and play goes to the left. On
your turn you either play one card face up on the discard pile, or draw
one card from the stock (which ends your turn). A card may be played if:

- it matches the **rank or suit** of the top card of the discard pile; or
- it is an **eight**, which may be played on anything. Whoever plays an
  eight names a suit, and the next player must play that suit or another
  eight.

In the standard game you may draw a card even when you could play.

**Empty stock:** when the stock runs out, the discard pile except its top
card is shuffled to make a new stock. If there is still nothing to draw,
a player may pass. A player who must pick up more cards than there are left
takes what there is.

## End of a hand and scoring

The first player to get rid of all their cards wins the hand. Everyone
else scores penalty points for the cards left in their hand:

| Card | Penalty |
|---|---|
| Eight | 50 |
| King, Queen, Jack | 10 |
| Ace | 1 |
| Two to Ten (not Eight) | face value |

If play is blocked (nobody can play or draw, and everyone has passed in
turn), the hand ends and every player scores their own cards.

The standard game is one hand: whoever goes out wins, and the others are
placed by their penalty points, lowest first. With a longer game, penalty
points add up over the hands; when someone reaches the target at the end
of a hand, the lowest total wins. If the lowest total is tied, another
hand is played.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Drawing | **Draw one card, any time**; only when unable, then may play the card drawn; only when unable, drawing until you can play | Standard: drawing one card is always allowed instead of playing, and ends the turn |
| Special cards | **Eights only**; Queens skip, Aces reverse, Twos draw two; Derf's Choice | The second choice is pagat's "typical" special cards, below; the third is Derf's Choice |
| When the stock runs out | **Shuffle the discards into a new stock**; no new stock | With no new stock, a player who cannot play passes |
| Game length | **One hand**, to 100 penalty points, to 200 penalty points | How long the game lasts |

**Special cards** (when chosen):

- **Queen:** the next player misses a turn (with two players, you play again).
- **Ace:** the direction of play reverses (no effect with two players).
- **Two:** the next player must play another Two or draw two cards. Twos
  stack: each Two in a row adds two cards for the player who finally
  draws. Drawing the penalty ends that player's turn. An eight cannot be
  played on a Two that is waiting to be answered.
- A special card that is a player's last card has no effect.
- If the first card turned up is special: an Ace makes play start to the
  dealer's right and go that way; a Two makes the first player play a Two
  or draw two; a Queen makes the player two to the dealer's left start.

## Derf's Choice

A house variation, chosen under **Special cards**. Everything above
applies, except:

- **Two packs:** 104 cards are shuffled together, so there are two of
  every card.
- **Seven cards each** are dealt, whatever the number of players.
- **Jacks are wild**, not eights: a Jack may be played on anything, and
  its player names the suit to follow.
- **Penalty points:** Jack 50, Four 40, Two 20; Ace, Seven, Eight, King
  and Queen 10; the other cards their number.
- **Ace:** the direction of play reverses. With two players, you have
  another go.
- **Two:** the next player picks up two cards, unless they play another
  Two on it, or a Four of the same suit.
- **Four:** the next player picks up four cards, unless they play a Four on
  it (a Two may not be played on a Four).
- **Pick-ups add up:** each Two or Four played on another adds to the total
  for the player who finally can't answer, so 2, 2, 4 (the Four matching the
  last Two's suit) makes 8, and four
  Fours in a row make 16. Picking up ends that player's turn; the next
  player then plays on the top card as usual.
- **Seven:** the next player misses a turn.
- **Eight:** you have another go, playing a card that matches the Eight
  (its suit, another Eight, or a Jack). If you can't, you draw.
- **No going out on a card that does something:** your last card can't be
  an Ace, Two, Four, Seven, Eight or Jack. If it is, you draw.
- **Drawing:** you draw only when you can't play, and keep drawing until
  you can (the Drawing option doesn't apply).
- **The first card turned up:** a Jack lets the dealer name the suit; an
  Ace makes play start to the dealer's right and go that way; a Two or Four
  makes the first player answer it or pick up; a Seven makes the player two
  to the dealer's left start. An Eight has no effect.
- **"Last card":** played in person, a player with one card left must say
  so, or pick up an extra card after playing their last one. Card Table
  announces it for everyone instead.

## Departures from pagat.com

- **"Last card":** pagat's players must say "last card" when they have one
  card left, or draw two. Card Table announces it for everyone (in the log,
  and beside the player's name), so there is nothing to forget.
- **Passing:** pagat says a player passes only when there is nothing to
  draw. With "only when unable" drawing, Card Table also lets a player who
  drew a playable card keep it and pass.
- **Blocked hands:** pagat mentions blocked hands only for the no-new-stock
  variation; Card Table ends any hand in which everyone passes in turn.
- **Longer games:** pagat's basic game has no target score. The longer
  games, with the lowest total winning, are Card Table's own choice.
- **Seats:** pagat allows up to 8 players (with two packs); Card Table
  allows 2 to 6 with one pack.

## Playing in Card Table

- **Playing:** click a card; cards you can't play are greyed out.
- **An eight** (a Jack in Derf's Choice): after playing it, press the
  button for the suit you name.
- **Drawing:** click the stock or press **Draw** (when the drawing option
  allows it). With "may play the card drawn", you can play the drawn card or
  press **Pass**. After a Two (or a Four in Derf's Choice), the button says
  how many you must pick up.

## Computer players

- **Beginner** plays a random card that fits.
- **Normal** keeps its eights back, plays the suit it holds most of, and
  names its longest suit.
- **Expert** tries each choice against guesses at the hidden hands that
  respect what it has seen (a player who drew on a suit holds none of it).
