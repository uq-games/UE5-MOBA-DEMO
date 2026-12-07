#include "MobaGameplayTags.h"

namespace MobaTags
{
	UE_DEFINE_GAMEPLAY_TAG(Team_Blue, "Team.Blue");
	UE_DEFINE_GAMEPLAY_TAG(Team_Red, "Team.Red");

	UE_DEFINE_GAMEPLAY_TAG(State_Dead, "State.Dead");
	UE_DEFINE_GAMEPLAY_TAG(State_CrowdControl_Stun, "State.CrowdControl.Stun");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Casting, "State.Combat.Casting");

	UE_DEFINE_GAMEPLAY_TAG(Event_Combat_BasicAttackHit, "Event.Combat.BasicAttackHit");
	UE_DEFINE_GAMEPLAY_TAG(Event_Combat_SkillQHit, "Event.Combat.SkillQHit");

	UE_DEFINE_GAMEPLAY_TAG(Data_Damage, "Data.Damage");

	UE_DEFINE_GAMEPLAY_TAG(Ability_Attack_Basic, "Ability.Attack.Basic");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Combat_Interruptible, "Ability.Combat.Interruptible");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Skill_Q, "Ability.Skill.Q");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Skill_W, "Ability.Skill.W");
	UE_DEFINE_GAMEPLAY_TAG(Ability_Skill_E, "Ability.Skill.E");

	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Skill_Q, "Cooldown.Skill.Q");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Skill_W, "Cooldown.Skill.W");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Skill_E, "Cooldown.Skill.E");

	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Combat_Hit, "GameplayCue.Combat.Hit");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Combat_SkillQImpact, "GameplayCue.Combat.SkillQImpact");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Status_Stun, "GameplayCue.Status.Stun");
}
