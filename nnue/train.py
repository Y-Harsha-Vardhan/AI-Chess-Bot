"""Train the small network that scores positions, and save it for the engine.

    python nnue/train.py positions.packed strategos.nnue [--epochs 30 | --hours 5]

The network sees the board twice, as the side to move and as the opponent, through the
same 768 -> HIDDEN layer. Both halves go through a clipped square and one output:

    score = 400 * (sum of clip(x, 0, 1)^2 * w + b)

It learns to predict a mix of the search's score and who won, both as expected results.
The saved file holds whole numbers, little-endian int16: 768 x HIDDEN input weights and
HIDDEN offsets (times 255), then 2 x HIDDEN output weights (times 64); last, the output
offset as an int32 (times 255 * 64).
"""

import argparse
import math
import time

import numpy as np
import torch

RECORD = np.dtype([("pieces", "<u2", 32), ("score", "<i2"), ("result", "<i2"), ("by_hand", "<i2")])
EMPTY = 768
CENTIPAWNS = 400          # one unit of network output
STEEPNESS = math.log(10)  # expected result = sigmoid(STEEPNESS * score / 400), as in tune.cpp
INPUT_SCALE, OUTPUT_SCALE = 255, 64
LIMIT = 1.98              # largest weight, so that the engine's int16 sums cannot overflow


class Network(torch.nn.Module):
    def __init__(self, hidden):
        super().__init__()
        self.input = torch.nn.Embedding(EMPTY + 1, hidden, padding_idx=EMPTY)
        self.offset = torch.nn.Parameter(torch.zeros(hidden))
        self.output = torch.nn.Linear(2 * hidden, 1)
        torch.nn.init.uniform_(self.input.weight, -0.1, 0.1)
        with torch.no_grad():
            self.input.weight[EMPTY] = 0

    def forward(self, pieces):
        # The opponent's view: colours swapped and the board flipped.
        other = torch.where(pieces == EMPTY, pieces, (pieces + 384) % 768 ^ 56)
        views = [self.input(p).sum(1) + self.offset for p in (pieces, other)]
        return self.output(torch.cat(views, 1).clamp(0, 1).square()).squeeze(1)


def batches(data, order, size, device):
    for start in range(0, len(order), size):
        part = data[np.sort(order[start:start + size])]
        yield tuple(torch.from_numpy(part[name].astype(kind)).to(device, non_blocking=True)
                    for name, kind in (("pieces", np.int32), ("score", np.float32),
                                       ("result", np.float32), ("by_hand", np.float32)))


def expected(units):
    return torch.sigmoid(STEEPNESS * units)


def save(network, path):
    def whole(x, scale):
        return np.round(x.detach().cpu().numpy() * scale).astype("<i2").tobytes()
    with open(path, "wb") as file:
        file.write(whole(network.input.weight[:EMPTY], INPUT_SCALE))
        file.write(whole(network.offset, INPUT_SCALE))
        file.write(whole(network.output.weight[0], OUTPUT_SCALE))
        file.write(np.array(round(network.output.bias.item() * INPUT_SCALE * OUTPUT_SCALE), "<i4").tobytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("positions")
    parser.add_argument("network")
    parser.add_argument("--hidden", type=int, default=128)
    parser.add_argument("--epochs", type=int, default=30)
    parser.add_argument("--hours", type=float, help="train for this long instead of a number of epochs")
    parser.add_argument("--batch", type=int, default=16384)
    parser.add_argument("--rate", type=float, default=1e-3)
    parser.add_argument("--trust", type=float, default=0.7, help="weight of the search's score; the rest is who won")
    args = parser.parse_args()

    device = "cuda" if torch.cuda.is_available() else "cpu"
    torch.manual_seed(1)
    rng = np.random.default_rng(1)
    data = np.memmap(args.positions, RECORD, "r")
    order = rng.permutation(len(data))
    held_back, training = order[:len(data) // 50], order[len(data) // 50:]
    print(f"{len(training)} positions to learn from, {len(held_back)} held back, on {device}", flush=True)

    network = Network(args.hidden).to(device)
    optimiser = torch.optim.AdamW(network.parameters(), args.rate, weight_decay=0)
    steps = args.epochs * math.ceil(len(training) / args.batch)

    def check():
        """Error against (the mixed target, who won) for the network and the hand-written evaluation."""
        sums = np.zeros(4)
        with torch.no_grad():
            for pieces, score, result, by_hand in batches(data, held_back, args.batch, device):
                won = result / 2
                target = args.trust * expected(score / CENTIPAWNS) + (1 - args.trust) * won
                for i, guess in enumerate((expected(network(pieces)), expected(by_hand / CENTIPAWNS))):
                    sums[2 * i] += ((guess - target) ** 2).sum().item()
                    sums[2 * i + 1] += ((guess - won) ** 2).sum().item()
        return sums / len(held_back)

    start = time.time()
    step = epoch = 0
    progress = 0.0
    while progress < 1:
        epoch += 1
        rng.shuffle(training)
        total = seen = 0
        for pieces, score, result, _ in batches(data, training, args.batch, device):
            # The learning rate falls smoothly to a hundredth over the whole training.
            for group in optimiser.param_groups:
                group["lr"] = args.rate * (0.01 + 0.99 * (1 + math.cos(math.pi * progress)) / 2)
            target = args.trust * expected(score / CENTIPAWNS) + (1 - args.trust) * result / 2
            loss = (expected(network(pieces)) - target).square().mean()
            optimiser.zero_grad(set_to_none=True)
            loss.backward()
            optimiser.step()
            with torch.no_grad():
                network.input.weight.clamp_(-LIMIT, LIMIT)
                network.output.weight.clamp_(-LIMIT, LIMIT)
            total += loss.item() * len(pieces)
            seen += len(pieces)
            step += 1
            progress = (time.time() - start) / 3600 / args.hours if args.hours else step / steps
            if progress >= 1:
                break
        net, net_won, hand, hand_won = check()
        print(f"epoch {epoch}: training {total / seen:.5f}, held back {net:.5f} (by hand {hand:.5f}), "
              f"who won {net_won:.5f} (by hand {hand_won:.5f}), {time.time() - start:.0f} s", flush=True)
        save(network, args.network)


if __name__ == "__main__":
    main()
