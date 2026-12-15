"""Reparent in memory, compare reflected CDOs, then persist only validated Blueprints."""
import json
from pathlib import Path
import unreal as u

assets = u.EditorAssetLibrary
editor = u.BlueprintEditorLibrary
root = '/Game/Blueprints/AbilitySystem/'
common = """StartupInputTag DamageEffectClass BaseDamage AttackDamageScale AbilityPowerScale
ManaBase ManaPerRank CooldownBase CooldownStep ActivationSound ImpactSound CritSound
AttackMontage StrikeTime Attacks Stages HitEventTag bCanHitStructures bStopMovementOnActivate
bOrientToAimDirection CooldownGameplayEffectClass CostGameplayEffectClass""".split()
extra = dict(Hainuo='Preview Shot MarkEffect Haste Recall Sweep Slow HalfHaste ExtraShot HalfMelee FullMelee',
             LiuEr='Preview HeavyMontage EnhancedEffect StunEffect SunkEffect SequenceEffect ChannelEffect AirborneEffect',
             Milady='Preview ActivationEffect Signal')
def export(v):
    if isinstance(v, u.Object):
        return v.get_path_name()
    if hasattr(v, 'export_text'):
        return v.export_text()
    if isinstance(v, u.Array):
        return [export(x) for x in v]
    return v

def migrate(preflight=False):
    report = {}
    dirty = []
    for hero in extra:
        for slot in ('Attack', 'Q', 'W', 'E'):
            name = f'GA_{hero}_{slot}'
            bp = assets.load_asset(root + hero + '/' + name)
            fields = common + ('ProjectileClass AttackRange MuzzleOffset' if name == 'GA_Milady_Attack' else extra[hero]).split()
            cdo = u.get_default_object(bp.generated_class())
            before = {k: cdo.get_editor_property(k) for k in fields}
            values = {k: export(v) for k,v in before.items()}
            report[name] = values
            u.log(name + ' ' + json.dumps(values))
            if preflight:
                continue
            parent = u.load_class(None, '/Script/MobaDemo.Moba' + name)
            assert parent
            if not isinstance(u.get_default_object(bp.generated_class()), getattr(u, 'Moba'+name)):
                editor.reparent_blueprint(bp, parent)
                editor.compile_blueprint(bp)
                new = u.get_default_object(bp.generated_class())
                for k,v in before.items():
                    if export(new.get_editor_property(k)) != values[k]:
                        new.set_editor_property(k,v)
                dirty.append(bp)
            editor.compile_blueprint(bp)
            assert isinstance(u.get_default_object(bp.generated_class()), getattr(u, 'Moba'+name)), name
            new = u.get_default_object(bp.generated_class())
            for k,v in values.items():
                assert export(new.get_editor_property(k)) == v, (name,k,v)
    for bp in dirty:
        assert assets.save_loaded_asset(bp, False)
    out = Path(u.Paths.project_saved_dir()) / 'Phase11_Verification'
    (out / ('GA_before.json' if preflight else 'GA_after.json')).write_text(json.dumps(report,indent=2))
    u.log('PHASE11 ARCH PASS 12/12')

if __name__ == '__main__':
    migrate()
