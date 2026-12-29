from discprobe import __main__, geo


class CdLadder(geo.Ladder):
    def _measure_ladder(self):
        cache = self.tp.summary.get("cache", {})
        # The PLDS DA8AESH serves half-turn reads from its eight-sector cache.
        if self.media == "cd" and self.tp.strategy == "plain" and cache.get("read_ahead_sectors", 0) >= 8:
            self.first_turns = (2.0, 4.0)
        return super()._measure_ladder()


geo.Ladder = CdLadder
__main__.main()
