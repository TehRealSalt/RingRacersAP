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


@dataclasses.dataclass()
class HaveGroupPercentage(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    item_name_group: str
    percent: int | FieldResolver = 1

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        if self.percent <= 0:
            return True_().resolve(world)

        if self.percent > 100:
            return False_().resolve(world)

        item_names = tuple(sorted(world.item_name_groups[self.item_name_group]))
        total = len(item_names)

        # +99 so that we round up
        count = ((self.percent * total) + 99) // 100

        return HasGroupUnique(self.item_name_group, count).resolve(world)


@dataclasses.dataclass()
class DriverWins(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    driver_item: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (Has(self.driver_item) & OptionFilter(CharWinsCount, 0, operator="gt")).resolve(world)


@dataclasses.dataclass()
class MapMysticMelody(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (Has("Follower: Mystic Melody") & CanReachRegion(self.map_name)).resolve(world)


@dataclasses.dataclass()
class HaveTimeAttack(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return Has("Time Attack Mode").resolve(world)


@dataclasses.dataclass()
class HavePrisonBreak(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return Has("Prison Break Mode").resolve(world)


@dataclasses.dataclass()
class HaveSPBAttack(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # Menu flow requires Time Attack be accessible too
        return HasAll("Time Attack Mode", "SPB Attack Mode").resolve(world)


@dataclasses.dataclass()
class MapTimeAttack(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (HaveTimeAttack() & CanReachRegion(self.map_name)).resolve(world)


@dataclasses.dataclass()
class MapPrisonBreak(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (HavePrisonBreak() & CanReachRegion(self.map_name)).resolve(world)


@dataclasses.dataclass()
class MapSPBAttack(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return (HaveSPBAttack() & CanReachRegion(self.map_name)).resolve(world)


@dataclasses.dataclass()
class HasAllCups(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return HasAll(*world.progressive_item_mapping["Progressive Cup Access"]).resolve(world)


@dataclasses.dataclass()
class HasAllMaps(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    exclude_map_name: str

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        all_access_items = []

        all_access_items += world.progressive_item_mapping["Progressive Cup Access"]
        all_access_items += list(world.item_name_groups["Maps"])
        all_access_items.remove(self.exclude_map_name)

        return HasAll(*all_access_items).resolve(world)


@dataclasses.dataclass()
class HasOrderedCups(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    cup_count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return HasAll(*world.progressive_item_mapping["Progressive Cup Access"][:self.cup_count]).resolve(world)


@dataclasses.dataclass()
class HasChaosEmeralds(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: Might be better to check the reachability of the first 7 cups -> Sealed Star entrances themselves?
        return HasOrderedCups(7).resolve(world)


@dataclasses.dataclass()
class HasAllEmeralds(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # TODO: Might be better to check the reachability of the first 7 cups -> Sealed Star entrances themselves?
        return HasOrderedCups(14).resolve(world)


@dataclasses.dataclass()
class HaveVicious(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        return Has("Gear 3 + GP Vicious Mode").resolve(world)


@dataclasses.dataclass()
class HaveMaster(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # Menu flow requires Vicious be accessible too
        return HasAll("Gear 3 + GP Vicious Mode", "GP Master Mode").resolve(world)


@dataclasses.dataclass()
class HasMedals(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    count: int

    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # may change later
        return Has("!Medal", count=self.count).resolve(world)


@dataclasses.dataclass()
class CanReachSealedStar(Rule["RingRacersWorld"], game="Dr. Robotnik's Ring Racers"):
    @override
    def _instantiate(self, world: "RingRacersWorld") -> Rule.Resolved:
        # may change later
        return Has("!Sealed Star Reachable").resolve(world)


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


def set_driver_challenge_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting driver challenge rules...')

    world.set_rule(
        world.get_location("Challenge - Driver: AiAi"),
        HaveVicious() & CanReachRegion("Monkey Mall")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Aigis"),
        CanReachRegion("Operator's Overspace")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Azusa Miura"),
        (Has("Driver: Honey") & CanReachRegion("765 Stadium")) | MapMysticMelody("765 Stadium")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Arle"),
        MapMysticMelody("Melty Manor")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Bark"),
        MapTimeAttack("Sub-Zero Peak") | DriverWins("Driver: Bean")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Battle Kukku XV"),
        MapTimeAttack("Vermilion Vessel") | DriverWins("Driver: Tails")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Bean"),
        CanReachRegion("Tinkerer's Arena") | DriverWins("Driver: Bark")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Big"),
        CanReachRegion("Emerald Coast")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Billy Hatcher"),
        CanReachRegion("Joypolis")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Blaze"),
        MapTimeAttack("Blizzard Peaks") | DriverWins("Driver: Silver")
    )

    #
    # "Challenge - Driver: Bomb" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Driver: Carol"),
        CanReachRegion("Aqua Tunnel")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Caterkiller"),
        (Has("Driver: Dr. Eggman") & CanReachRegion("Desert Palace")) | DriverWins("Driver: Motobug")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Chao"),
        Has("Follower: Chao Egg") | MapMysticMelody("City Escape")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Chaos Zero"),
        (Has("Driver: Sonic") & CanReachSealedStar()) | DriverWins("Driver: Tikal")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Charmy"),
        MapTimeAttack("Isolated Island") | DriverWins("Driver: Espio")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Chuchu"),
        CanReachRegion("Neon Resort")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Cluckoid"),
        CanReachRegion("Tree Ring")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Cream"),
        Has("Driver: Blaze") & CanReachRegion("Leaf Storm")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Ecco"),
        CanReachRegion("Azure Axiom")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Eggrobo"),
        Has("Driver: Knuckles")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Emerl"),
        CanReachRegion("Tails' Lab")
    )

    #
    # "Challenge - Driver: Espio" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Driver: Flicky"),
        Has("Driver: Motobug")
    )

    if locations.location_name_allowed(world, "Challenge - Driver: Gum"):
        gum_location = world.get_location("Challenge - Driver: Gum")
        world.set_rule(
            gum_location,
            HaveGroupPercentage("Spray Cans", 75)
        )
        # Requires over 50% of colors, exclude
        gum_location.progress_type = LocationProgressType.EXCLUDED

    world.set_rule(
        world.get_location("Challenge - Driver: Gutbuster"),
        HasAll("Driver: Bomb", "Driver: Heavy") & MapTimeAttack("Sundae Drive")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Headdy"),
        MapMysticMelody("Northern District")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Heavy"),
        MapPrisonBreak("Electra Clacker") | DriverWins("Driver: Bomb")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Heavy Magician"),
        HaveGroupPercentage("Drivers", 50)
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Honey"),
        CanReachRegion("Death Egg's Eye") # | MapTimeAttack("Death Egg's Eye")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Jack Frost"),
        CanReachRegion("SRB2 Frozen Night")
        # Technically always possible to crash the game,
        # but we probably don't want that in logic.
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Jet"),
        CanReachRegion("Sky Babylon")
    )

    #
    # "Challenge - Driver: Orenzo"
    #

    #
    # "Challenge - Driver: Mail" is always possible by technicality,
    # but we don't want to expect people to get this logically by
    # standing inside of of the infinite ring machine for 2 million
    # years. Requirement was nerfed to 9999, and expect enough cups
    # to be unlocked to get it naturally. My math is that 200 rings
    # is on the low end of what you can get in a regular race. So,
    # we need to be able to finish 50 race maps, which means we
    # need access to 10 cups.
    #
    world.set_rule(
        world.get_location("Challenge - Driver: Mail"),
        HasGroup("Cups", 10)
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Maria"),
        MapMysticMelody("Lost Colony")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Mecha Sonic"),
        HaveVicious() & Has("Driver: Knuckles") & CanReachRegion("Sky Sanctuary")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Metal Knuckles"),
        Has("Driver: Tails Doll") | DriverWins("Driver: Metal Sonic")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: NiGHTS"),
        MapMysticMelody("Avant Garden")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Orta"),
        CanReachSealedStar()
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Pulseman"),
        CanReachRegion("Kodachrome Void")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Rappy"),
        CanReachRegion("Las Vegas")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Ray"),
        Has("Driver: Mighty")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Redz"),
        CanReachRegion("Hidden Palace")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Rouge"),
        # Technically possible in Free Play, but it's inconvenient
        # to access as a single player, so require Prison Break.
        MapPrisonBreak("Security Hall") | DriverWins("Driver: Knuckles")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Sakura Shinguji"),
        CanReachRegion("Hanagumi Hall")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Shadow"),
        CanReachRegion("Lost Colony") | DriverWins("Driver: Sonic")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Silver"),
        CanReachRegion("Mega Collision Chaos") | DriverWins("Driver: Blaze")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Surge"),
        MapMysticMelody("Emerald Hill")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Tails Doll"),
        MapMysticMelody("Regal Ruin")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Tikal"),
        MapMysticMelody("Coastal Temple") | DriverWins("Driver: Chaos Zero")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Vectorman"),
        CanReachRegion("Dark Fortress")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Whisper"),
        CanReachRegion("Withering Chateau")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Wonder Boy"),
        MapMysticMelody("Darkvile Castle 2")
    )

    world.set_rule(
        world.get_location("Challenge - Driver: Zipp"),
        MapMysticMelody("Hidden Palace")
    )

    ring_the_racer_location = world.get_location("Challenge - Driver: Ring the Racer")
    world.set_rule(
        ring_the_racer_location,
        Has("Driver: Mail") & CanReachRegion("Sunbeam Paradise: Controls")
    )
    ring_the_racer_location.progress_type = LocationProgressType.EXCLUDED

    world.set_rule(
        world.get_location("Challenge - Driver: Trouble Bruin"),
        HaveVicious() & Has("Driver: Headdy") & CanReachRegion("Trap Tower")
    )


def set_follower_challenge_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting follower challenge rules...')

    world.set_rule(
        world.get_location("Challenge - Follower: Motobuddy"),
        CanReachRegion("Motobug Motorway")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Buzz Bomber"),
        CanReachRegion("Honeycomb Hollow")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Newtron"),
        MapSPBAttack("Mega Green Hill")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Orbinaut"),
        CanReachSealedStar()
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Jaws"),
        Has("Driver: Sonic") & CanReachRegion("Labyrinth")
    )

    #
    # "Challenge - Follower: Bomb" is always possible, currently
    #

    #
    # "Challenge - Follower: Motobricks" is always possible...
    # ...but it's forced playtime, so make it always filler
    #
    motobricks_location = world.get_location("Challenge - Follower: Motobricks")
    motobricks_location.progress_type = LocationProgressType.EXCLUDED

    world.set_rule(
        world.get_location("Challenge - Follower: Uni-Uni"),
        MapMysticMelody("Star Light")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Chaos Emerald"),
        HasChaosEmeralds()
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Anton"),
        CanReachRegion("Palmtree Panic")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mosqui"),
        Has("Driver: Amy")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Ga"),
        MapMysticMelody("Collision Chaos")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Tonbo"),
        MapSPBAttack("Lavender Shrine")
    )

    #
    # "Challenge - Follower: Poh-Bee" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Follower: Bata-pyon"),
        CanReachRegion("Spring Yard")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Kabasira"),
        Has("Driver: Metal Sonic")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Hotaru"),
        CanReachRegion("Trap Tower")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: UFO"),
        (Has("Driver: Silver") & CanReachRegion("CD Special Stage 8")) | MapPrisonBreak("CD Special Stage 8")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Goddess"),
        MapTimeAttack("Angel Arrow Classic")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Sol"),
        MapTimeAttack("Hill Top")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Flasher"),
        CanReachRegion("Mystic Cave")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Jellygnite"),
        (Has("Encore Mode") & CanReachRegion("Hydro City")) | MapMysticMelody("Sunbeam Paradise: Controls")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Aquis"),
        MapMysticMelody("Storm Rig")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Octus"),
        MapMysticMelody("Rusty Rig")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Asteron"),
        CanReachRegion("Hard-Boiled Stadium")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Egg Pod"),
        Has("Driver: Dr. Eggman") & CanReachRegion("Metropolis")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Nebula"),
        Has("Follower: Tornado") & CanReachRegion("SilverCloud Island")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Tornado"),
        CanReachRegion("Angel Island")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Meramora Jr."),
        Has("Driver: Caterkiller") & CanReachRegion("Angel Island")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Buggernaut"),
        CanReachRegion("Pestilence")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Bubbles"),
        CanReachRegion("Marble Garden")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Balloon"),
        CanReachRegion("Carnival Night")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Barrel"),
        CanReachRegion("Carnival Night")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mushmeanie"),
        (Has("Driver: Cluckoid") & CanReachRegion("Tree Ring")) | MapPrisonBreak("Fungal Dimension")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Technosqueek"),
        CanReachRegion("Mega Flying Battery")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Chainspike"),
        CanReachRegion("Death Egg")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Spikebonker"),
        CanReachRegion("Death Egg")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Hyudoro"),
        CanReachRegion("Mega Sandopolis")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Super Emerald"),
        HasAllEmeralds()
    )

    spb_jr_location = world.get_location("Challenge - Follower: S.P.B. Jr.")
    world.set_rule(
        spb_jr_location,
        HasMedals(777)
    )
    # Requires over 50% of medals, exclude
    spb_jr_location.progress_type = LocationProgressType.EXCLUDED

    # "Challenge - Follower: Prison Egg" has been nerfed to 40 Prisons rounds.
    # Getting this naturally expects 10 cups to be played in both Grand Prix
    # and in Prison Break Mode.
    world.set_rule(
        world.get_location("Challenge - Follower: Prison Egg"),
        HasGroup("Cups", 10) & Has("Prison Break Mode")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Burboom"),
        Has("Driver: Espio") & CanReachRegion("Isolated Island")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Bushbubble"),
        CanReachRegion("World 1 Map")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Gotcha"),
        CanReachRegion("Bigtime Breakdown")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Motorspike"),
        Has("Driver: Charmy")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Piranhy"),
        MapMysticMelody("Sunbeam Paradise: Rings")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Ticktock"),
        MapTimeAttack("Joypolis")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Scouter"),
        Has("Driver: Motobug") & CanReachRegion("Gems Museum")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Snowman"),
        CanReachRegion("Blue Mountain 2")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Firefly"),
        Has("Driver: Flicky") & CanReachRegion("SEGA Saturn")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Whirl"),
        CanReachRegion("Gust Planet")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mecha Hiyoko"),
        CanReachRegion("Aqueduct Crystal")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Silver Sonic"),
        MapSPBAttack("Chaos Chute")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Frogger"),
        HasAll("Driver: Big", "Follower: Froggy") & CanReachRegion("Wood")
    )

    #
    # "Challenge - Follower: Bombaberry" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Follower: Spidal Tap"),
        CanReachRegion("Robotnik Winter")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Bomblur"),
        HaveVicious() & CanReachRegion("Turquoise Hill")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mukaka"),
        Has("Driver: Vectorman")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Sandoom"),
        CanReachRegion("Roasted Ruins")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Gaikoko"),
        MapMysticMelody("Haunted Ship")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Chao"),
        Has("Follower: Chao Egg")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Chao Egg"),
        CanReachRegion("Barrier Cup")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Froggy"),
        CanReachRegion("Emerald Coast")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Spinner"),
        Has("Driver: Sonic") & CanReachRegion("Speed Highway")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Kart Kiki"),
        Has("Driver: Metal Sonic")
    )

    #
    # "Challenge - Follower: Bowling Pin" is always possible, currently.
    # The condition has been nerfed to 1 minute instead of 10 to
    # make it less annoying.
    #

    world.set_rule(
        world.get_location("Challenge - Follower: Hint Orb"),
        Has("Driver: Tikal") & CanReachSealedStar()
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Jet Booster"),
        CanReachRegion("Hot Shelter")
    )

    chaclon_location = world.get_location("Challenge - Follower: Chaclon")
    world.set_rule(
        chaclon_location,
        HaveMaster() & CanReachRegion("Pico Park")
    )

    #if (medalsanity):
    #    add_rule(
    #        chaclon_location,
    #        HasMedals(200),
    #        "or"
    #    )

    world.set_rule(
        world.get_location("Challenge - Follower: Hero Chao"),
        HasAll("Driver: Sonic", "Follower: Chao") & CanReachRegion("Hero Chao Garden")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Dark Chao"),
        HasAll("Driver: Shadow", "Follower: Chao") & CanReachRegion("Dark Chao Garden")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mono Beetle"),
        CanReachRegion("City Escape")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Gold Beetle"),
        CanReachRegion("City Escape")
    )

    #
    # "Challenge - Follower: Attack Boo" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Follower: Boo"),
        Has("Driver: Rouge") & CanReachRegion("Darkvile Castle 1")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Chaos Drive"),
        CanReachSealedStar()
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Emerald Radar"),
        Has("Driver: Knuckles") & CanReachRegion("Meteor Herd")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mystic Melody"),
        CanReachRegion("Lost Colony")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Cheese"),
        Has("Driver: Cream")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Egg Flapper"),
        MapPrisonBreak("Power Plant")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Klagen"),
        CanReachRegion("Water Palace")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Gold Klagen"),
        MapTimeAttack("Water Palace")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Hermit Crab"),
        CanReachRegion("Sunbeam Paradise: Brakes")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Splats"),
        MapMysticMelody("Press Garden")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Marble UAP"),
        MapPrisonBreak("Mega Marble")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Claw Guy"),
        CanReachRegion("Advent Angel")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Bubbler's Mother"),
        MapSPBAttack("Chemical Facility")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Spinpole"),
        CanReachRegion("Vermilion Vessel")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Flysquid"),
        CanReachRegion("Hydro Plant")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Final Duck"),
        Has("Driver: Billy Hatcher") & CanReachRegion("Kodachrome Void")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Tridrill"),
        HaveVicious() & CanReachRegion("Rumble Ridge")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Cappy"),
        HaveVicious() & CanReachRegion("Recycle B Cup")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Jetarang"),
        CanReachRegion("Recycle A Cup")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Balldron"),
        Has("Driver: Metal Knuckles") & CanReachRegion("Crimson Core")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Bomber"),
        HaveVicious() & CanReachRegion("Ice Paradise")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Gyro"),
        CanReachRegion("Gravtech Dimension 5")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: SRB1 Crawla"),
        HaveVicious() & CanReachRegion("SRB2 Frozen Night") & (HasGroup("Engine Class C") | HasGroup("Engine Class F") | HasGroup("Engine Class I"))
    )

    world.set_rule(
        world.get_location("Challenge - Follower: GuardRobo"),
        MapMysticMelody("Technology Tundra")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: HotRobo"),
        CanReachRegion("Mega Lava Reef")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Pyrex"),
        CanReachRegion("Mega Cup")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Spybot 2000"),
        CanReachRegion("Thunder Piston")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: SRB2 Crawla"),
        Has("Driver: Bomb") & CanReachRegion("SRB2 Meadow Match")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mean Bean"),
        HasAll("Driver: Dr. Eggman", "Follower: Has Bean") & CanReachRegion("Egg Cup")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: C.H.R.O.M.E."),
        CanReachRegion("Virtual Highway")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Tridentz"),
        CanReachRegion("Nova Shore")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Stegospike"),
        Has("Driver: Redz") & CanReachRegion("Nova Shore")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Flicky Turncoat"),
        Has("Driver: Flicky")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Manegg"),
        MapMysticMelody("Nova Shore")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Blend Eye"),
        CanReachRegion("Adventure Example")
    )

    #
    # "Challenge - Follower: Flicky" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Follower: Red Flicky"),
        CanReachRegion("Scarlet Gardens")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Pink Flicky"),
        CanReachRegion("Diamond Dust")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Green Flicky"),
        CanReachRegion("Regal Ruin")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Clucky"),
        Has("Driver: Cluckoid")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Fish"),
        CanReachRegion("Mega Aqua Lake")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Puffin"),
        CanReachRegion("Sub-Zero Peak")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Dove"),
        CanReachRegion("Flash Cup")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Canary"),
        CanReachRegion("Endless Mine 1") & HasAny("Driver: Billy Hatcher", "Driver: Motobug")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Bat"),
        CanReachRegion("Darkvile Castle 2")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Has Bean"),
        Has("Driver: Arle")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Nomi"),
        Has("Driver: Arle")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Glyph"),
        Has("Driver: Ecco") & CanReachRegion("Crystal Island")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Asterite"),
        MapMysticMelody("Azure Axiom")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Controller"),
        HaveMaster() & HasAllEmeralds()
    )

    # Not including Trouble Bruin is intentional, but keep an
    # eye on if the main game fixes this issue
    # TODO: make "Guest Driver" a group?
    world.set_rule(
        world.get_location("Challenge - Follower: Orblet"),
        HasAll(
            "Driver: AiAi",
            "Driver: Aigis",
            "Driver: Arle",
            "Driver: Azusa Miura",
            "Driver: Billy Hatcher",
            "Driver: Carol",
            "Driver: Chuchu",
            "Driver: Ecco",
            "Driver: Gum",
            "Driver: Headdy",
            "Driver: Jack Frost",
            "Driver: Mail",
            "Driver: NiGHTS",
            "Driver: Orta",
            "Driver: Pulseman",
            "Driver: Rappy",
            "Driver: Sakura Shinguji",
            "Driver: Vectorman",
            "Driver: Wonder Boy"
        )
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Kobu"),
        CanReachRegion("Hanagumi Hall")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: The Cake From Hell"),
        Has("Driver: Gutbuster") & CanReachRegion("Spring Cup")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Billiards Cactus"),
        Has("Driver: AiAi") & CanReachRegion("Mirage Saloon")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Mag"),
        MapMysticMelody("Las Vegas")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Bacura"),
        MapPrisonBreak("Media Studio")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Cacodemon"),
        MapPrisonBreak("Dead Simple")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Shade Core"),
        Has("Driver: Carol") & CanReachRegion("Aqua Tunnel")
    )

    world.set_rule(
        world.get_location("Challenge - Follower: Ancient Gear"),
        CanReachRegion("The Egg Carrier: Playground")
    )


def set_cup_challenge_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting cup challenge rules...')

    #
    # "Challenge - Ring Cup" is always possible, currently
    #

    #
    # Page 1-1's challenges: beat the previous cup
    #
    world.set_rule(
        world.get_location("Challenge - Sneaker Cup"),
        Has("Ring Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Spring Cup"),
        Has("Sneaker Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Barrier Cup"),
        Has("Spring Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Invincible Cup"),
        Has("Barrier Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Emerald Cup"),
        Has("Invincible Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Extra Cup"),
        Has("Emerald Cup Access") & CanReachRegion("Sunbeam Paradise: Brakes")
    )

    #
    # Page 1-2's challenges: beat Extra cup
    #
    world.set_rule(
        world.get_location("Challenge - S.P.B. Cup"),
        Has("Extra Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Rocket Cup"),
        Has("Extra Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Aqua Cup"),
        Has("Extra Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Lightning Cup"),
        Has("Extra Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Flame Cup"),
        Has("Extra Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Super Cup"),
        Has("Extra Cup Access") & CanReachRegion("Sunbeam Paradise: Drifting")
    )

    #
    # Egg Cup challenge: beat all previous cups
    #
    world.set_rule(
        world.get_location("Challenge - Egg Cup"),
        HasOrderedCups(13)
    )

    #
    # Page 2's challenges: beat all previous cups OR get the Chaos Emerald on previous page's corresponding cup.
    #
    # It is always possible to get the Chaos Emerald, so use logic for Chaos Emerald.
    # Might need to revisit this if we have a "no Sealed Stars" logic mode.
    #
    world.set_rule(
        world.get_location("Challenge - Goggles Cup"),
        Has("Ring Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Timer Cup"),
        Has("Sneaker Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Grow Cup"),
        Has("Spring Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Chao Cup"),
        Has("Barrier Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Wing Cup"),
        Has("Invincible Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Mega Cup"),
        Has("Emerald Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Phantom Cup"),
        Has("Extra Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Flash Cup"),
        Has("S.P.B. Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Swap Cup"),
        Has("Rocket Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Shrink Cup"),
        Has("Aqua Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Bomb Cup"),
        Has("Lightning Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Power Cup"),
        Has("Flame Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Genesis Cup"),
        Has("Super Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Skate Cup"),
        Has("Egg Cup Access")
    )

    #
    # Page 3's challenges: Beat last cup on previous row w/ Chaos Emerald
    #
    # Again, may need revisited, see Page 2
    #
    world.set_rule(
        world.get_location("Challenge - Recycle A Cup"),
        Has("Phantom Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Recycle B Cup"),
        Has("Skate Cup Access")
    )


def set_extras_challenge_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting extras challenge rules...')

    #
    # "Challenge - Prison Break Mode" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Special Mode"),
        HasChaosEmeralds()
    )

    world.set_rule(
        world.get_location("Challenge - Gear 3 + GP Vicious Mode"),
        Has("Egg Cup Access") | CanReachRegion("The Egg Carrier: Playground")
    )

    #
    # "Challenge - Time Attack Mode" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - GP Master Mode"),
        HasAllEmeralds()
    )

    encore_location = world.get_location("Challenge - Encore Mode")
    world.set_rule(
        encore_location,
        HasAllCups()
    )
    # Requires over 50% of cups, exclude
    encore_location.progress_type = LocationProgressType.EXCLUDED

    spb_attack_location = world.get_location("Challenge - SPB Attack Mode")
    world.set_rule(
        spb_attack_location,
        HasAll("Encore Mode", "Time Attack Mode") & HasMedals(500)
    )
    # Requires over 50% of medals, exclude
    spb_attack_location.progress_type = LocationProgressType.EXCLUDED

    #
    # "Challenge - Online Play" is always possible, currently
    #

    #
    # "Challenge - Alternate Titlescreen" is always possible, currently
    #

    #
    # "Challenge - Egg TV" is always possible, currently
    #

    if locations.location_name_allowed(world, "Challenge - Sound Test"):
        sound_test_location = world.get_location("Challenge - Sound Test")
        world.set_rule(
            sound_test_location,
            HaveGroupPercentage("Alt. Music", 25)
        )

    #
    # "Challenge - Playing with Addons" is always possible, currently
    #

    #
    # "Challenge - The Egg Carrier: Playground" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Sunbeam Paradise: Brakes"),
        Has("Ring Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Sunbeam Paradise: Drifting"),
        Has("Spring Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Sunbeam Paradise: Items"),
        Has("Invincible Cup Access")
    )

    world.set_rule(
        world.get_location("Challenge - Sunbeam Paradise: Springs"),
        Has("Rocket Cup Access") | Has("Goggles Cup Access")
    )

    test_run_location = world.get_location("Challenge - Lost & Found: Test Run")
    world.set_rule(
        test_run_location,
        HasAllMaps("Test Run Access")
    )
    # Requires over 50% of cups+maps, exclude
    # (even if you can load an addon to get out of logic)
    test_run_location.progress_type = LocationProgressType.EXCLUDED

    world.set_rule(
        world.get_location("Challenge - Lost & Found: Hidden Palace"),
        CanReachRegion("Hidden Palace")
    )

    #
    # "Challenge - Lost & Found: Test Track" is always possible, currently
    #

    world.set_rule(
        world.get_location("Challenge - Lost & Found: Route 1980"),
        CanReachRegion("Route 1980")
    )

    #
    # "Challenge - Lost & Found: Duel Busters" is always possible, currently
    #


def set_alt_music_challenge_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting alt music challenge rules...')

    if locations.location_group_allowed(world, "CD Milestones"):
        milestone_locations = list(world.location_name_groups["CD Milestones"])

        total_bonus_rounds = 0
        for index, cup_def in jsondata.rr_cup_defs.items():
            for map_index in cup_def["map_list"]:
                map_def = jsondata.rr_map_defs[map_index]
                if map_def["type"] == "battle":
                    total_bonus_rounds += 1

        cd_counter = 1
        for _ in milestone_locations:
            location_name = "Challenge - Prison Egg CD #{}".format(cd_counter)
            location = world.get_location(location_name)

            required_bonus_rounds = min(cd_counter, total_bonus_rounds)
            world.set_rule(
                location,
                Has("!Bonus Round Reachable", count=required_bonus_rounds)
            )

            if required_bonus_rounds > total_bonus_rounds:
                # exclude this location, since it explicitly requires grinding
                location.progress_type = LocationProgressType.EXCLUDED

            cd_counter += 1

    # Don't forget this one weirdo
    if locations.location_name_allowed(world, "Challenge - Alt. Music: Popcorn Workshop"):
        popcorn_workshop_location = world.get_location("Challenge - Alt. Music: Popcorn Workshop")
        world.set_rule(
            popcorn_workshop_location,
            MapTimeAttack("Popcorn Workshop")
        )
        # Requires platinum medal
        popcorn_workshop_location.progress_type = LocationProgressType.EXCLUDED


def set_challenge_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting challenge rules...')

    if locations.location_group_allowed(world, "Challenges"):
        set_driver_challenge_location_rules(world)
        set_follower_challenge_location_rules(world)
        set_cup_challenge_location_rules(world)
        set_extras_challenge_location_rules(world)

    set_alt_music_challenge_location_rules(world)


def set_all_location_rules(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting location rules...')
    set_challenge_location_rules(world)


def set_completion_condition(world: RingRacersWorld) -> None:
    logging.debug('RingRacers:: Setting goal rules...')

    # TODO: Add more goal types!
    world.set_completion_rule(
        Has("!Cup Trophy", count=world.options.goal_num_trophies.value)
    )
