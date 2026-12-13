#pragma once

#include "NativeGameplayTags.h"

namespace MobaTags
{
	// 阵营标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Team_Blue);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Team_Red);

	// 单位状态标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_CrowdControl_Stun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Combat_Casting);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Combat_BasicAttackHit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Combat_SkillQHit);

	// SetByCaller 数据标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);

	// 技能与普攻标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack_Basic);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Combat_Interruptible);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Skill_Q);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Skill_W);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Skill_E);

	// 冷却标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Skill_Q);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Skill_W);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Skill_E);

	// 表现层 GameplayCue 标签（必须以 GameplayCue. 开头）
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Combat_Hit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Combat_SkillQImpact);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Status_Stun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Unit_Hero);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Unit_Minion);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Unit_Minion_Melee);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Unit_Minion_Ranged);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Unit_Structure);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Unit_Structure_Tower);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Unit_Structure_Nexus);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Structure_Protected);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Match_Ended);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Structure_Destroyed);
}
