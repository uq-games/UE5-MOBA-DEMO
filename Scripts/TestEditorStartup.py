"""Post-smoke check for the UE 5.9 Chinese editor. Run via RunPhase.ps1 10 Startup Scripts/TestEditorStartup.py."""
import unreal as u

i18n = u.InternationalizationLibrary
language = i18n.get_current_language()
locale = i18n.get_current_locale()
u.log(f'STARTUP language={language} locale={locale}')
# Unreal maps the zh-CN language request to its zh-Hans translation resources.
assert language in ('zh-Hans', 'zh-CN') and locale == 'zh-CN', (language, locale)
for namespace, key, native in [
    ('UE::UnifiedErrorTest', 'Empty', 'Empty error'),
    ('StructuredLogFormatTest', 'EmitterSubheaderText',
     'Found {IntegerPositive} {IntegerPositive}|plural(one=error,other=errors)!'),
    ('StructuredLogFormatTest', 'ObjectX', '`{{Object/X}, {Object/Y}, {Object/Z}`}'),
]:
    value = u.TextLibrary.find_text_in_live_table_advanced(namespace, key)
    assert value, (namespace, key)
    text = str(value)
    u.log(f'STARTUP restored {namespace}.{key} = {text}')
    assert text and text != native, (namespace, key, text)
u.log('EDITOR STARTUP PASS')
