"""Keep a rerun under its caller's phase so it cannot replace prior sign-off images."""
def evidence_dir(scripts, tested, *, beside_log=False):
    """Gallery reruns use separate directories. Raw gate inputs must travel with the log they verify."""
    import re
    import unreal as u
    # Match only the log path. An editor script may itself live under another phase.
    command = u.SystemLibrary.get_command_line()
    current = re.search(r'(?:^|\s)-abslog="?[^"\r\n]*?[/\\]Phase([^/\\"]+)_Verification[/\\]', command, re.I)
    owner = current.group(1) if current else str(tested)
    suffix = 'Verification' if beside_log or owner == str(tested) else 'Regression' + str(tested)
    out = scripts.parent / 'Saved' / f'Phase{owner}_{suffix}'
    out.mkdir(exist_ok=True, parents=True)
    return out
