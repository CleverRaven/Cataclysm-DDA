# Wounds

Wound is a type, that affects specific bodyparts. It's similar in this to effects, but it can be applied only on specific bodyparts, and their ability to be aided/repaired using wound_fix.
Bad wounds should, generally, affect a lot of limb_scores. Most open untreated wounds shouldn't heal and should get infected when the ability for wounds to get infected/turn into another wound with time is added.

Wounds should generally be tiered into: 1, 2, 3, 4, or small/light, medium, bad, terrible. You should append _"tier" at the end of the id. The last tier is 4/terrible because small medium and bad do not neccesarily refer to how large the wound is. a bad stab wound be a deep stab wound, same for a bad cut. Tiers are just a suggestion to help wounds make more sense. Numbers are the preferred type of tier used to make it clearer which wounds are worse than others, which come before/after, and to make it easier to insert wounds between other wounds.

A light wounds should generally have minimal effects, a medium would should hinder you but not too much, a single bad wound should be a significant hinderance. Some wounds like broken bones should hinder you extremely.

Scratches should bleed less than cuts, lacerations caused by bash damage should be less common than bruises and bleed about as much as scrathes.

Bruises should hinder you less than other types of wounds.

### wound

```jsonc
  {
    "id": "scratch",
    "type": "wound",
    "name": { "str": "scratch", "str_pl": "scratches" },
    "description": "Foobar.",
    "weight": 10, // weight of a wound, determines the chance of this specific wound to be picked when limb takes damage. Default 1
    "limit": 2, // limits amount of wounds of this type you can get per limb
    "damage_types": [ "cut", "bash" ], // taking these type of damage can apply wound
    "damage_required": [ 1, 1000 ], // smallest and highest damage that is required for this wound to be applied
    "pain": [ 1, 10 ], // when wound is applied, it would give character this random amount of pain rolled between this two numbers. Default 0
    "severity": "MAJOR", // Severity of the wound, ie how quickly NPC/player should react to it. Values can be MINOR (default), MAJOR and CRITICAL.  For example, any bleeding wound should have at least MAJOR severity
    "healing_time": [ "2 hours", "25 days" ], // how long this wound need time to be fully healed. Rolled randomly when applied, supposed to be adjusted by wound_fix.
                                              // Affected by health/lifestyle, with -200 slowing down to 0.5x, and +200 speeding up to 1.5x, and `REGEN_WOUND` enchantment
                                              // Default infinite duration
    "wound_progression": [ { "id": "deep_scratch", "chance": 10 } ], // taking damage on bodypart with this limb may worsen it. chance is range from 0% to 100%
    "limb_scores": [ 
      { 
        "score": "lift", // if wounded part has this limb score, it will be decreased by this amount
        "value": 0.15  // `value` simply subtracts the score, so limb with lift score 0.5 will have lift score dropped to 0.35 
      },
      { 
        "score": "grip",
        "mod": 0.15  // for `mod`, the game will first sums all the `mod` of the same score, and then multiplies the final value by [ 1 - total ]
      },           // so single wound with mod 0.15 corresponds to 15% reduction of grip. so if limb score is 0.5, it will be decreased to 0.425
    ],           // flat reduction is applied first, mod is applied later
    "progress_timer": [ { } ], // see wound_timer 
    "mod_values": [ // defines variety of effect that happen over time while wound is presented
      {
        "type": "PAIN", // type of said effect. Currently supported are PAIN (increases the pain value of wound until treated), BLEED (drips some blood on the ground) and VITAMIN (decreases specific vitamin in character body)
        "rate": "2 seconds", // how often said effect happens
        "amount": 3, // when happens, how big the change would be? +3 pain every 2 seconds, in case of this particulare object
        "cap_min": -20, // if used, value will not be decreased beyond this value. Default INT_MIN
        "cap_max": 20 // if used, value will not be increased beyond this value, Default INT_MAX
      },
      { "type": "VITAMIN", "vitamin_id": "redcells", "rate": "1 seconds", "amount": -1 } // if VITAMIN type, `vitamin_id` is used to specify the vitamin that should be modified
    ],
    "armor_penalty": { "bash": 10, "cut": 10 }, // if this bodypart provides `armor`, this wound reduces this armor by this flat amount. Amount is slowly restored the more healed the wound is
    "periodic_message": { // used to send messages into log when such wound is presented. Reserve for the most important one
      "message": "OH NO YOUR WOUND ON YOUR %s IS BLEEDING CLOSE IT CLOSE IT CLOSE IT!", // argument %s is body part name
      "rate": "2 seconds"
    },
    "flags": [ "FLAG_A", "FLAG_B" ], // optional array of flag IDs attached to this wound type to be used as filter by u_mod_wounds / npc_mod_wounds
    "whitelist_flags": [ "FLAG_A", "FLAG_B" ], // only character that has any of these flags can receive this wound
    "blacklist_flag": [ "FLAG_C", "FLAG_D" ], // if chartacter has any of these flags, they cannot receive this wound
    "whitelist_body_part_types": [ "leg", "arm" ], // if used, this wound can be applied only at bodyparts of this type. Possible values are: head, torso, sensor, mouth, arm, hand, leg, foot, wing, tail, other
    "blacklist_body_part_types": [ "torso", "sensor" ], // if used, this wound cannot be applied on bodyparts of this type.
    "whitelist_bp_with_flag": [ "LIMB_UPPER" ], // only body parts with this flags can receive the wound.
    "blacklist_bp_with_flag": [ "BIONIC_LIMB" ], // Bodyparts with this flags cannot receive this wound.
  }
```

#### wound flags
wounds use following flags:

| flag| description |
|---|---|
| `BONE_WOUND` | Used to denote bone-related wounds |

#### wound-related flags
The following flags interact with wounds:

| flag| description |
|---|---|
| `ARMUS_GUNSHOT_PROTECTION` | A character with this flag cannot receive catastrophic torso gunshot wounds.  They can still receive catastrophic headshots  |
| `BONELESS` | Used ON bodyparts without bones, making those bodyparts immune to broken bones |
| `BRUISE_IMMUNE` | A character with this flag cannot receive bruise wounds |

### wound_fix

Wound fix is a way for wounds to be treated. You should append _fix to the end of a wound fix.

Wound fixes support everything recipes support.

```jsonc
  {
    "id": "bandage_the_bleeding",
    "type": "wound_fix",
    "name": "bandage the bleeding",
    "description": "Foobar.",
    "time": "2 hours", // how long it takes to apply this wound fix. Assume time that character without necessary skills and proficiencies (if is_mandatory is false)
    "skills": [ 
      { 
        "skill": "mechanics", 
        "level": 1, 
        "time_save": 0.9, // multiplies the would fix time by this amount if skill is presented; default 1.0
        "is_mandatory": true // if true, lacking this prof would prevent you from using this wound fix. Default true
       }
    ],
    "wounds_removed": [ "scratch" ], // wounds removed when this fix is applied.
    "wounds_added": [ "scratch" ], // wounds added when fix is applied
    "wounds_applicable" : [ "scratch" ],  // for cases when wound fix do not remove the wound, but applies temporary timer on it, 
                                          // this can be used to define which wounds should be affected by it
    "timers_added": [ { } ], // see wound_timer 
    "success_msg": "Tada.",
    "mod_hp": 10, // if used, the HP of bodypart will be healed by this amount when wound fix is used; negative number will damage the limb instead 
    "requirements": [ [ "gun_cleaning", 1 ] ], // requirements that dictate tools and materials needed to apply this fix
    "proficiencies": [
      {
        "proficiency": "prof_wound_care", // id of prof required
        "time_save": 0.9, // multiplies the would fix time by this amount if prof is presented; default 1.0
        "is_mandatory": true  // if true, lacking this prof would prevent you from using this wound fix. Default false
      }
    ]
  }
```

### wound_timer
While not inherently its own type, wound timers are used in multiple areas and so share the syntax. As of now, wounds can define their own timers, and more timers can be added via wound_fix (and, in the future, via eoc)

```jsonc
  {
    "id": "wound_progress_id",  // optional. if omitted, an ID is automatically generated as `<wound_id>_to_<to_wound>_<index>` (or `to_none` if `to_wound` is unset). 
                                // Specify manually only if you want a custom ID or one that stays stable if timers are reordered
    "time": [ "48 hours", "84 hours" ],  // when the effect of this timer will be applied; actual time will be rolled between these two durations
    "to_wound": "bruise_small", // when timer will finish, this wound will be applied, and original wound will be deleted. 
                                // Lack of to_wound would simply delete the wound after expiring.
    "flags": [ 
      "MAIN_TIMER",     // flags that are property of this timer.
      "NATURAL_HEALING" // explanation of what every possible flag does is below
    ],
    "provides_flags": [ 
      "CLEANED",     // flags that will be applied to a whole wound if this timer is ticking.
      "BANDAGED"     // similarly, details are below
    ],
    "eocs": [ "DO_X", "DO_Y" ], // array of eocs that will be fired when this timer will end.
    "grace_period": "12 hours", // if timer was provided by wound fix, and this wound fix provides specific flag, character would have this much time to reapply the fix without losing it's effects
    "message": "The bruising on your %s is faint now, and will soon disappear.", // message that will be printed when this timer expires; argument %s is body part name.
    "chance": 20 // 0% to 100% chance to apply this specific would; if failed, the duration will be rerolled, and wound will tick once again
  }
```

Possible use cases:
```jsonc
  {
    "//": "wound heals and naturally disappears in 24-36 hours. Better be used in wound definition",
    "time": [ "1 days", "1 days 12 hours" ],
    "flags": [ "NATURAL_HEALING" ]
  },
  {
    "//": "roll infection every 1-2 hours with 20% chance (5% if cleaned)",
    "time": [ "1 hours", "2 hours" ],
    "provides_flags": [ "IDK_INFECTIONS_ARE_NOT_HERE_YET_BUT_I_GUESS_IT_WOUND_BE_HANDLED_BY_FLAG" ],
    "chance": 20
  },
  {
    "//": "bandage the wound, expires in 1.5 days",
    "time": [ "1 days", "1 days 12 hours" ],
    "provides_flags": [ "BANDAGED" ],
    "grace_period": "12 hours",
    "message": "The bandages on your %s are getting oozy.  You might want to change them."
  } 
```

#### progress_timer flags
progress_timer uses next flags:

| flag| description |
|---|---|
| `DELETE_WOUND` | Used if timer, after it's expiration, should remove the wound (like when healing). Same as `MAIN_TIMER`, if a wound has only one `progress_timer` and it has `NATURAL_HEALING`, it will get `DELETE_WOUND` autoassigned |
| `INFECTIOUS` | This wound can potentially get worse and get infected |
| `KILL_CHARACTER` | If used, after expiring, character that has this wound will be killed |
| `MAIN_TIMER` | Used by the game to declare this specific timer as a main one, so the game knows how to scale the pain and HP penalty as healing goes. If a wound has only one `progress_timer` and it has `NATURAL_HEALING`, it will get `MAIN_TIMER` autoassigned |
| `NATURAL_HEALING` | This wound is organic, and its healing, if present, is affected by character lifestyle and REGEN_WOUND enchantment |
| `NO_PASSIVE_PROGRESS` | Prevents the timer from advancing during passive time progression, while allowing it to be explicitly advanced or rewound via `u_mod_wounds` / `npc_mod_wounds`. *Bionics should have this* unless subject to `NATURAL_HEALING`. |

#### progress_timer provides_flags
progress_timer allows to provide next flags to wound:

| flag| description |
|---|---|
| `CLEANED` | This wound was washed, and if it had INFECTIOUS flag, the chance of it triggering is reduced by 75% |
| `BANDAGED` | This wound was bandaged, and heals twice as fast |
