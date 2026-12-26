#pragma once
// Card Mod, in the game's ten levels of eleven cards. The reward includes
// the output quantity when a single refinement produces multiple items.
namespace card_recipes {
struct Progress {
    int target=-1,owned=0;
    unsigned slots=0;
};
struct Recipe {const wchar_t* card; int need; const wchar_t* reward;};
constexpr int elnoyle=52,per_level=11,levels=10;
constexpr Recipe recipes[]={
    {L"Geezard",1,L"5 Screws"}, {L"Funguar",1,L"M-Stone Piece"}, {L"Bite Bug",1,L"M-Stone Piece"},
    {L"Red Bat",1,L"Vampire Fang"}, {L"Blobra",4,L"Rune Armlet"}, {L"Gayla",1,L"Mystery Fluid"},
    {L"Gesper",1,L"Black Hole"}, {L"Fastitocalon-F",5,L"Water Crystal"}, {L"Blood Soul",1,L"Zombie Powder"},
    {L"Caterchipillar",1,L"Spider Web"}, {L"Cockatrice",1,L"Cockatrice Pinion"},

    {L"Grat",1,L"Magic Stone"}, {L"Buel",1,L"Magic Stone"}, {L"Mesmerize",1,L"Mesmerize Blade"},
    {L"Glacial Eye",1,L"Arctic Wind"}, {L"Belhelmel",1,L"Saw Blade"}, {L"Thrustaevis",1,L"Shear Feather"},
    {L"Anacondaur",1,L"Venom Fang"}, {L"Creeps",1,L"Coral Fragment"}, {L"Grendel",1,L"Dragon Fin"},
    {L"Jelleye",1,L"Magic Stone"}, {L"Grand Mantis",1,L"Sharp Spike"},

    {L"Forbidden",1,L"Betrayal Sword"}, {L"Armadodo",1,L"Dino Bone"}, {L"Tri-Face",1,L"Curse Spike"},
    {L"Fastitocalon",1,L"Water Crystal"}, {L"Snow Lion",1,L"North Wind"}, {L"Ochu",1,L"Ochu Tentacle"},
    {L"SAM08G",1,L"Running Fire"}, {L"Death Claw",1,L"Sharp Spike"}, {L"Cactuar",1,L"Cactus Thorn"},
    {L"Tonberry",1,L"Chef's Knife"}, {L"Abyss Worm",1,L"Windmill"},

    {L"Turtapod",5,L"Healing Mail"}, {L"Vysage",1,L"Wizard Stone"}, {L"T-Rexaur",2,L"Dino Bone"},
    {L"Bomb",1,L"Bomb Fragment"}, {L"Blitz",1,L"Dynamo Stone"}, {L"Wendigo",1,L"Steel Orb"},
    {L"Torama",5,L"Life Ring"}, {L"Imp",1,L"Wizard Stone"}, {L"Blue Dragon",4,L"Fury Fragment"},
    {L"Adamantoise",3,L"Turtle Shell"}, {L"Hexadragon",3,L"Red Fang"},

    {L"Iron Giant",3,L"Star Fragment"}, {L"Behemoth",10,L"Barrier"}, {L"Chimera",10,L"Regen Ring"},
    {L"PuPu",1,L"Hungry Cookpot"}, {L"Elastoid",1,L"Steel Pipe"}, {L"GIM47N",1,L"10 Fast Ammo"},
    {L"Malboro",4,L"Malboro Tentacle"}, {L"Ruby Dragon",10,L"Inferno Fang"}, {L"Elnoyle",10,L"Energy Crystal"},
    {L"Tonberry King",1,L"Chef's Knife"}, {L"Wedge, Biggs",1,L"X-Potion"},

    {L"Fujin, Raijin",1,L"X-Potion"}, {L"Elvoret",1,L"10 Death Stones"}, {L"X-ATM092",2,L"Turtle Shell"},
    {L"Granaldo",1,L"G-Returner"}, {L"Gerogero",10,L"Circlet"}, {L"Iguion",1,L"Cockatrice Pinion"},
    {L"Abadon",1,L"30 Dark Ammo"}, {L"Trauma",1,L"30 Demolition Ammo"}, {L"Oilboyle",1,L"30 Fire Ammo"},
    {L"Shumi Tribe",5,L"Gambler Spirit"}, {L"Krysta",1,L"10 Holy Stones"},

    {L"Propagator",1,L"G-Mega-Potion"}, {L"Jumbo Cactuar",1,L"Cactus Thorn"}, {L"Tri-Point",40,L"Jet Engine"},
    {L"Gargantua",10,L"Strength Love"}, {L"Mobile Type 8",1,L"10 Shell Stones"}, {L"Sphinxara",1,L"G-Mega-Potion"},
    {L"Tiamat",1,L"10 Flare Stones"}, {L"BGH251F2",1,L"10 Protect Stones"}, {L"Red Giant",1,L"5 Meteor Stones"},
    {L"Catoblepas",1,L"Rename Card"}, {L"Ultima Weapon",1,L"Ultima Stone"},

    {L"Chubby Chocobo",1,L"100 LuvLuv G"}, {L"Angelo",1,L"100 Elixirs"}, {L"Gilgamesh",1,L"10 Holy Wars"},
    {L"MiniMog",1,L"100 Pet Houses"}, {L"Chicobo",1,L"100 Gysahl Greens"}, {L"Quezacotl",1,L"100 Dynamo Stones"},
    {L"Shiva",1,L"100 North Winds"}, {L"Ifrit",1,L"3 Elem Atk"}, {L"Siren",1,L"3 Status Atk"},
    {L"Sacred",1,L"100 Dino Bones"}, {L"Minotaur",1,L"10 Adamantine"},

    {L"Carbuncle",1,L"3 Glow Curtains"}, {L"Diablos",1,L"100 Black Holes"}, {L"Leviathan",1,L"3 Doc's Codes"},
    {L"Odin",1,L"100 Dead Spirits"}, {L"Pandemona",1,L"100 Windmills"}, {L"Cerberus",1,L"100 Lightweights"},
    {L"Alexander",1,L"3 Moon Curtains"}, {L"Phoenix",1,L"3 Phoenix Spirits"}, {L"Bahamut",1,L"100 Megalixirs"},
    {L"Doomtrain",1,L"3 Status Guards"}, {L"Eden",1,L"3 Monk's Codes"},

    {L"Ward",1,L"3 Gaea's Rings"}, {L"Kiros",1,L"3 Accelerators"}, {L"Laguna",1,L"100 Heroes"},
    {L"Selphie",1,L"3 Elem Guard"}, {L"Quistis",1,L"3 Samantha Souls"}, {L"Irvine",1,L"3 Rocket Engines"},
    {L"Zell",1,L"3 Hyper Wrists"}, {L"Rinoa",1,L"3 Magic Armlets"}, {L"Edea",1,L"3 Royal Crowns"},
    {L"Seifer",1,L"3 Diamond Armors"}, {L"Squall",1,L"3 Three Stars"}
};
static_assert(std::size(recipes)==per_level*levels);
constexpr bool valid(int id){return id>=0&&id<per_level*levels;}
constexpr int level(int id){return valid(id)?1+id/per_level:0;}
constexpr int change_level(int id,int step){
    const int next=(level(id)+step+levels+1)%(levels+1);
    return next?(next-1)*per_level:-1;
}
constexpr int change_card(int id,int step){
    return valid(id)?id-id%per_level+(id+step+per_level)%per_level:-1;
}
}
