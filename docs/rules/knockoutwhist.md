# Knockout Whist

Source: Knock-Out Whist as described on pagat.com
(<https://www.pagat.com/whist/kowhist.html>), with the options below.
Card Table's own wording.

## Players and cards

2 to 7 players, each for themselves, with a standard 52-card deck. In each
suit the cards rank A (high), K, Q, J, 10 down to 2. Play goes clockwise
(to the left).

## Deal

A game is at most seven hands. In the first hand everyone is dealt 7 cards;
in each later hand one fewer, down to 1 card each in the seventh.

The first dealer is chosen at random; the deal passes to the left, to the
next player still in. In the first hand the next card of the pack is turned
face up and its suit is **trumps**.

## Trumps after the first hand

The player who took the most tricks in the previous hand looks at their new
cards and then chooses trumps. If several players tied for the most tricks,
they cut and the winner of the cut chooses.

## Play

- The player on the dealer's left leads to the first trick; any card may be
  led.
- The others play in turn. You must follow the suit led if you can; if you
  can't, you may play any card.
- A trick is won by the highest trump in it, or if it has no trump, by the
  highest card of the suit led. The winner leads to the next trick.

## Knocked out

A player who takes **no tricks** in a hand is knocked out and is dealt no
more cards.

**The dog's life:** the first player in the game to take no tricks is not
knocked out at once. In the next hand they are dealt one card, and they may
play it on any trick they choose: on each turn they either play it or
**knock** to keep it for later. On the last trick of the hand they must
play it. If they knock when they would lead, the next player leads and the
knocker plays last to that trick. If the dog's-life player wins a trick,
they are back in with a full hand next time (and the next player still
holding cards leads); if not, they are knocked out. If several players take
no tricks in the hand where the first dog's life is given, they all get
one. After that, there are no more dog's lives.

## Winning

The last player left in wins. If more than one player reaches the seventh
hand, the winner of its single trick wins the game.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Dog's life | **on**, off | Off: any player who takes no tricks is knocked out at once |
| Trumps | **most tricks chooses**, turn up a card | Turn up a card: every hand's trumps are set by turning up the card after the deal, as in the first hand |

## Departures

- **Dealing when the player on the dealer's left is knocked out:** pagat
  suggests that player deals the next hand before leaving, so the lead is
  fair. Card Table simply passes the deal to the next player still in, and
  the player after the dealer leads.
- **Ties after the last hand** can't happen: the last hand is a single trick.
- **Standings:** after the winner, players are placed by how long they
  lasted, then by the tricks they took in the whole game.

## Playing in Card Table

- **Playing:** click a card; cards you may not play are greyed out.
- **Choosing trumps:** press one of the four suit buttons.
- **Dog's life:** click your card to play it, or press **Knock**.
- The name plates show each player's tricks this hand, "Dog's life", or
  "Knocked out". The sidebar shows the hand, trumps, the dealer, who has a
  dog's life and who is still in.

## Computer players

- **Beginner** chooses its longest suit as trumps and plays by simple rules
  of thumb; with a dog's life it plays its card at a random moment.
- **Normal** chooses the suit that should win it most tricks, plays to win
  tricks cheaply, and with a dog's life plays its card only when it will
  win the trick.
- **Expert** tries each choice (trump suit, card, knock) against guesses at
  the hidden hands, playing the hand out with the Normal player; staying in
  counts most, then knocking others out, then extra tricks.
