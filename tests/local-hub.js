// DRGTestKit, Full Rig, 1280x720, fresh test profiles. Install Mod Hub + DRGLib.
// Single player: EWI installed. Two players: install EWI only on the guest.
async function scenario(ctx) {
    const all = cls => actors(cls, rig);
    const controllers = () => all('BP_EwiAuto_C');
    if (host && cfg.players === 2) {
        assert(!controllers().length, 'clean host', controllers().length);
        return;
    }

    await wait(5500);
    // Dismiss the startup notice before opening the Hub on this test window.
    await windowEvent({op:'click', x:642, y:509, ms:170});
    await wait(1700);
    await windowEvent({op:'key', code:13, ms:140});
    await wait(1800);
    const open = async () => {
        await windowEvent({op:'key', code:72, ms:180});
        await wait(3900);
    };
    const entryCount = async () => {
        let seen = 0, matches = 0;
        for (const item of FindAllOf('MenuItem_C') || []) {
            if (!name(item)?.includes('ModHub_C_') || !name(call(item,'GetParent'))) continue;
            if (String(call(get(item,'ButtonText'),'GetText')) === 'Enemy Wave Indicator') matches++;
            if (++seen % 8 === 0) await wait(30);
        }
        return matches;
    };
    await open();
    if (!await entryCount()) await wait(6800);
    const state = {
        local: all('BP_EwiLocal_C').length, adapter: all('BP_EwiHub_C').length,
        hub: all('Mod_ModHub_C').length, controllers: controllers().length, entries: await entryCount()
    };
    assert(state.local === 1 && state.adapter === 1 && state.hub === 1 && state.entries === 1,
        'one local page', state);
    assert(state.controllers === (host ? 1 : 0), 'wave controller count', state);

    const hub = all('Mod_ModHub_C')[0], adapter = all('BP_EwiHub_C')[0];
    const prefs = get(all('BP_EwiLocal_C')[0],'Settings');
    const select = async () => {
        call(hub,'OpenHub');
        await wait(450);
        if (!name(get(adapter,'SettingsPage'))) call(adapter,'GetModPages');
        const page = get(adapter,'SettingsPage');
        assert(!!name(page), 'page returned', name(page));
        call(hub,'SelectPage',page);
        await wait(850);
        const parent = name(call(page,'GetParent'));
        assert(!!parent && parent.endsWith('.PageContainer'), 'page attached', parent);
        assert(!!name(prefs) && name(get(page,'Settings')) === name(prefs), 'local preferences', name(prefs));
        return page;
    };
    const reopen = async () => {
        call(hub,'CloseHub');
        await wait(1200);
        await open();
        const count = await entryCount();
        assert(count === 1, 'single entry after reopening', count);
        return select();
    };
    const page = await reopen();
    const duration = get(prefs,'Duration') === 15 ? 12 : 15;
    call(get(page,'InputDuration'),'SetValue',duration);
    await wait(200);
    const handled = pressRigWidget(ctx.peer.pc,get(page,'ApplyButton'),'Enter');
    assert(handled, 'confirm Apply and save through Slate', handled);
    await wait(950);
    const disk = call(statics,'LoadGameFromSlot','EnemyWaveIndicator_v1',0);
    const values = {live:get(prefs,'Duration'), disk:name(disk) ? get(disk,'Duration') : null};
    assert(values.live === duration && values.disk === duration, 'saved duration', values);
    if (host) {
        const controller = controllers()[0];
        assert(name(get(controller,'Settings')) === name(prefs) && get(controller,'DurationSec') === duration,
            'controller applied shared settings', get(controller,'DurationSec'));
    }
    const again = await reopen();
    assert(call(get(again,'InputDuration'),'GetValue') === duration, 'restored duration', duration);
    assert(controllers().length === state.controllers, 'unchanged controller count', controllers().length);
    await windowEvent({op:'screen',name:'reopened'});
    call(hub,'CloseHub');
    await wait(1800);
}
