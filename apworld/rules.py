from __future__ import annotations

import logging
import dataclasses

from typing import TYPE_CHECKING
from typing_extensions import override

from BaseClasses import LocationProgressType
from rule_builder.options import OptionFilter
from rule_builder.rules import (
    Rule,
    True_, False_,
    Has, HasAll, HasAny,
    HasGroup, HasGroupUnique,
    CanReachRegion
)

from . import regions, locations, items, jsondata
from .options import CharWinsCount

if TYPE_CHECKING:
    from .world import RingRacersWorld

#
# Helper rules
#

@dataclasses.dataclass()
class HasOrderedCups(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    cup_count: int
    skip_count: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return HasAll(*world.progressive_item_mapping["Progressive Cup Access"][self.skip_count:self.cup_count]).resolve(world)


@dataclasses.dataclass()
class HasSkin(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    skin_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        item_name = jsondata.skin_to_item_name[self.skin_name.casefold()]
        return Has(item_name).resolve(world)


@dataclasses.dataclass()
class MapReachable(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        map_data = jsondata.rr_map_defs[self.map_name.casefold()]
        region_id = map_data["label"]
        return CanReachRegion(region_id).resolve(world)


@dataclasses.dataclass()
class CupReachable(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    cup_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        cup_data = jsondata.rr_cup_defs[self.cup_name.casefold()]
        item_name = cup_data["item"]
        return Has(item_name).resolve(world)

#
# Ring Racers rules
#

@dataclasses.dataclass()
class PlayTime(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    ticks: int = 0
    seconds: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class RoundsPlayed(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int
    gametype: str = ""

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        cups_needed = 0

        match self.gametype.casefold():
            case "race":
                cups_needed = (self.count // 5)
            case "prisons":
                cups_needed = (self.count // 2)
            case "special":
                cups_needed = self.count
            case "":
                cups_needed = (self.count // 8)
            case _:
                return False_().resolve(world)

        cups_needed = max(1, cups_needed)
        return HasGroupUnique("Cups", cups_needed).resolve(world)


@dataclasses.dataclass()
class TotalRings(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        cups_needed = (self.count // 200)
        cups_needed = max(1, cups_needed)
        return HasGroupUnique("Cups", cups_needed).resolve(world)


@dataclasses.dataclass()
class TotalTumbleTime(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    ticks: int = 0
    seconds: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        if self.seconds > 0:
            self.ticks = self.seconds * 35

        cups_needed = (self.ticks // 35)
        cups_needed = max(1, cups_needed)
        return HasGroupUnique("Cups", cups_needed).resolve(world)


@dataclasses.dataclass()
class OverallTime(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    ticks: int = 0
    seconds: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        rule = UnlockPercent(group="Maps", percent=100)
        rule &= HasAll("Time Attack Mode", "Prison Break Mode")
        return rule.resolve(world)


@dataclasses.dataclass()
class MapVisited(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return MapReachable(self.map_name).resolve(world)


@dataclasses.dataclass()
class MapBeaten(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return MapReachable(self.map_name).resolve(world)


@dataclasses.dataclass()
class MapEncore(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (Has("Encore Mode") & MapReachable(self.map_name)).resolve(world)


@dataclasses.dataclass()
class MapSPBAttack(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (HasAll("Time Attack Mode", "SPB Attack Mode") & MapReachable(self.map_name)).resolve(world)


@dataclasses.dataclass()
class MapMysticMelody(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (Has("Follower: Mystic Melody") & MapReachable(self.map_name)).resolve(world)


@dataclasses.dataclass()
class MapTime(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (Has("Time Attack Mode") & MapReachable(self.map_name)).resolve(world)


@dataclasses.dataclass()
class CharacterWins(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    skin_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (HasSkin(self.skin_name) & OptionFilter(CharWinsCount, 0, operator="gt")).resolve(world)


@dataclasses.dataclass()
class AllCupRecords(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    last_cup_name: str = ""
    trophy: str = ""
    difficulty: str = ""

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        progressive_cups = world.progressive_item_mapping["Progressive Cup Access"]
        cup_items: tuple[str, ...] = []

        if self.last_cup_name:
            end = next(
                (i for i, name in enumerate(progressive_cups) if name == self.last_cup_name),
                len(progressive_cups),
            )
            cup_items = progressive_cups[:end]
        else:
            cup_items = tuple(sorted(progressive_cups))

        rule = HasAll(*cup_items)

        match self.difficulty.casefold():
            case "hard":
                rule &= Has("Gear 3 + GP Vicious Mode")
            case "master":
                rule &= HasAll("Gear 3 + GP Vicious Mode", "GP Master Mode")
            case _:
                pass

        return rule.resolve(world)


@dataclasses.dataclass()
class AllChaos(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    difficulty: str = "normal"

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: check emerald items once emerald shuffle is added
        rule = HasOrderedCups(7)

        match self.difficulty.casefold():
            case "hard":
                rule &= Has("Gear 3 + GP Vicious Mode")
            case "master":
                rule &= HasAll("Gear 3 + GP Vicious Mode", "GP Master Mode")
            case _:
                pass

        return rule.resolve(world)


@dataclasses.dataclass()
class AllSuper(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    difficulty: str = "normal"

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: check emerald items once emerald shuffle is added
        rule = HasOrderedCups(7, skip_count=7)

        match self.difficulty.casefold():
            case "hard":
                rule &= Has("Gear 3 + GP Vicious Mode")
            case "master":
                rule &= HasAll("Gear 3 + GP Vicious Mode", "GP Master Mode")
            case _:
                pass

        return rule.resolve(world)


@dataclasses.dataclass()
class AllEmeralds(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    difficulty: str = "normal"

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: check emerald items once emerald shuffle is added
        rule = HasOrderedCups(14)

        match self.difficulty.casefold():
            case "hard":
                rule &= Has("Gear 3 + GP Vicious Mode")
            case "master":
                rule &= HasAll("Gear 3 + GP Vicious Mode", "GP Master Mode")
            case _:
                pass

        return rule.resolve(world)


@dataclasses.dataclass()
class TotalMedals(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: Make real medal item & add medalsanity option
        return Has("!Medal", count=self.count).resolve(world)


@dataclasses.dataclass()
class Emblem(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    emblem_id: int
    access_map_name: str
    access_items: tuple[str, ...]

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: Make emblems into items & add shuffle emblems option
        rule = MapReachable(self.access_map_name)

        if len(self.access_items) > 0:
            rule &= HasAll(*self.access_items)

        return rule.resolve(world)


@dataclasses.dataclass()
class UnlockPercent(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    percent: int
    group: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        if self.percent <= 0:
            return True_().resolve(world)

        if self.percent > 100:
            return False_().resolve(world)

        item_names = tuple(sorted(world.item_name_groups[self.group]))
        total = len(item_names)

        # +99 so that we round up
        count = ((self.percent * total) + 99) // 100
        count = min(count, total)

        return HasGroupUnique(self.group, count).resolve(world)


@dataclasses.dataclass()
class Addon(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return False_().resolve(world)


@dataclasses.dataclass()
class Credits(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class Replay(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class Crash(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return False_().resolve(world)


@dataclasses.dataclass()
class TutorialSkip(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class TutorialDone(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class PlaygroundRoute(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return False_().resolve(world)


@dataclasses.dataclass()
class IsGrandPrix(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class IsBonusRound(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class IsTimeAttack(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return Has("Time Attack Mode").resolve(world)


@dataclasses.dataclass()
class IsPrisonBreak(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # possible to reach in Grand Prix mode, w/o Prison Break mode
        return True_().resolve(world)


@dataclasses.dataclass()
class IsSealedStar(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # possible to reach in Grand Prix mode, w/o Special mode
        return True_().resolve(world)


@dataclasses.dataclass()
class IsMap(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return MapReachable(self.map_name).resolve(world)


@dataclasses.dataclass()
class IsCharacter(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    skin_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return HasSkin(self.skin_name).resolve(world)


@dataclasses.dataclass()
class IsEngineClass(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    engine_class: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        group_name = "Engine Class " + self.engine_class
        return HasGroup(group_name).resolve(world)


@dataclasses.dataclass()
class IsFollower(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    follower_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        item_name = jsondata.follower_to_item_name[self.follower_name.casefold()]
        return Has(item_name).resolve(world)


@dataclasses.dataclass()
class IsDifficulty(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    difficulty: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        match self.difficulty.casefold():
            case "hard":
                return Has("Gear 3 + GP Vicious Mode").resolve(world)
            case "master":
                return HasAll("Gear 3 + GP Vicious Mode", "GP Master Mode").resolve(world)
            case _:
                return True_().resolve(world)


@dataclasses.dataclass()
class IsGear(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    gear: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        match self.gear:
            case 3:
                return Has("Gear 3 + GP Vicious Mode").resolve(world)
            case _:
                return True_().resolve(world)


@dataclasses.dataclass()
class PodiumCup(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    cup_name: str = ""
    grade: str = ""
    trophy: str = ""

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        if self.cup_name:
            return CupReachable(self.cup_name).resolve(world)

        return True_().resolve(world)


@dataclasses.dataclass()
class PodiumPrize(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class PodiumNoContinues(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishCool(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishPerfect(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishAllPrisons(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class Survive(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class NoContest(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class SmashUFO(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class ChasedBySPB(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require SPB unlocked once item shuffle is in
        return True_().resolve(world)


@dataclasses.dataclass()
class MapDestroyObjects(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str
    objects_label: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return MapReachable(self.map_name).resolve(world)


@dataclasses.dataclass()
class MakeRetire(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    skin_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return HasSkin(self.skin_name).resolve(world)


@dataclasses.dataclass()
class FinishPlace(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    placement: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishPlaceExact(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    placement: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishGrade(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    grade: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishTime(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    ticks: int = 0
    seconds: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishTimeExact(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    ticks: int = 0
    seconds: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FinishTimeLeft(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    ticks: int = 0
    seconds: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class Rings(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class RingsExact(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class Speedometer(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    percent: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class DraftDuration(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    ticks: int = 0
    seconds: int = 0

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class GrowConsecutiveBeams(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require Shrink when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class Trigger(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    trigger: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FallOff(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    requirement: bool

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class TouchOffroad(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    requirement: bool

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class TouchSneakerPanel(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    requirement: bool

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class RingDebt(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    requirement: bool

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class Faulted(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    requirement: bool

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class TripwireHyuu(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require Hyuu when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class WhipHyuu(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require Hyuu when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class SPBNeuter(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require SPB and Lightning Shield when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class LandmineDunk(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require Landmine when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class HitMidair(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require damaging item when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class HitDrafterLookback(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require damaging item when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class GiantRacerShrunkenOrbi(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require Grow + Shrink + Orbi when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class ReturnMarkToSender(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require Egg Mark when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class AllAncientGears(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class TrackHazard(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    requirement: bool
    race_lap: int = -1

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class TargetAttackMethod(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    attack_method: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require correct items for attack method when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class GachabomMiser(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require Gachabom when item shuffle is added
        return True_().resolve(world)


@dataclasses.dataclass()
class WetPlayer(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    wet_level: str = "Standard"
    label: str = "water"

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: require waterplaning item when item shuffle is added (?)
        return True_().resolve(world)


@dataclasses.dataclass()
class HasPrisonEggCD(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return Has("!Bonus Round Reachable", count=self.count).resolve(world)


@dataclasses.dataclass()
class MapSprayCan(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # these are attached to the region, not the challenge board,
        # so map reachable check would be overkill
        return True_().resolve(world)


@dataclasses.dataclass()
class RtRPassword(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


@dataclasses.dataclass()
class FirstBoot(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return True_().resolve(world)


def set_all_rules(world: RingRacersWorld) -> None:
    set_all_entrance_rules(world)
    set_all_location_rules(world)
    set_completion_condition(world)


def set_all_entrance_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting entrance rules...')

    for index, cup_def in jsondata.rr_cup_defs.items():
        access_item = cup_def.get("item", None)
        if access_item:
            cup_entrance_name = "Cup Select to " + cup_def["label"]
            world.set_rule(world.get_entrance(cup_entrance_name), Has(access_item))

    for index, map_def in jsondata.rr_map_defs.items():
        access_item = map_def.get("item", None)
        if access_item:
            if map_def["type"] == "tutorial":
                map_entrance_name = "Tutorial to " + map_def["label"]
            elif map_def.get("item", None):
                map_entrance_name = "Lost & Found to " + map_def["label"]
            else:
                continue

            map_entrance = world.get_entrance(map_entrance_name)
            map_rule = Has(access_item)

            if world.options.simple_map_access and not map_def.get("no_visit_needed", False):
                map_rule &= CanReachRegion(map_def["label"])

            world.set_rule(map_entrance, map_rule)


def set_all_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting location rules...')
    for loc_name, loc_data in jsondata.rr_location_defs.items():
        rule_data = loc_data.get("logic", None)
        if rule_data:
            logging.debug('RingRacers:: Trying rule for {}...'.format(loc_name))
            rule = world.rule_from_dict(rule_data)

            try:
                location = world.get_location(loc_name)
            except KeyError:
                # ignore excluded locations
                pass
            else:
                logging.debug('RingRacers:: Cool! A rule: {}'.format(rule))
                world.set_rule(location, rule)


def set_completion_condition(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting goal rules...')

    # TODO: Add more goal types!
    world.set_completion_rule(
        Has("!Cup Trophy", count=world.options.goal_num_trophies.value)
    )
