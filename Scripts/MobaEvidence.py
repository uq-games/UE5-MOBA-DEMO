"""Keep a rerun under its caller's phase so it cannot replace prior sign-off images."""
def evidence_dir(scripts, tested):
    import re
    import unreal as u
    current=re.search(r'[/\\]Phase(\w+)_Verification[/\\]', u.SystemLibrary.get_command_line())
    owner=current.group(1) if current else str(tested)
    suffix='Verification' if owner==str(tested) else 'Regression'+str(tested)
    out=scripts.parent/'Saved'/f'Phase{owner}_{suffix}'
    out.mkdir(exist_ok=True,parents=True)
    return out
