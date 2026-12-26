import {classExperienceTitle, renderClassLevels} from './classlevels.js';
import {renderEquipmentSetBonuses} from './equipmentsetbonuses.js';
import {renderRivals} from './rivals.js';
import {renderRandomBattles} from './randombattles.js';
import { uiText } from '../ui/interface-language.js';
import { parseXlce } from '../lib/pakd.js';
import { AI_ENTRY, AI_PLUS_REMOVAL_DEFAULTS, BEHAVIOURS, STOCK_AI_ROWS, W, aiLabels, behaviourRow } from '../game/aiprofiles.js';

const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

const TRAP_BEHAVIOUR = {base: 11, set: {[W.friendlyDamage]: -2000}};

export class IntegratedMods {
  constructor(ed) {
    this.ed = ed; // DataEditor (dat, original, races, ctx)
    this.mods = [{key:"menu-controls",title:"Menu controls",applied:()=>!!ed.menuMods?.enabledIn('menu'),changed:()=>!!ed.menuMods?.dirtyIn('menu'),render:(detail,onChange)=>ed.menuMods.render(detail,onChange,ed)},this.statusBehaviours()];
    this.mods.push({key:'expanded-loadout',title:'Expand Skill & Spell Slots',
      applied:()=>!!ed.menuMods?.value.expandedLoadout,
      changed:()=>!!ed.menuMods?.dirtyIn('expanded-loadout'),
      render:(detail,onChange)=>ed.menuMods.renderExpandedLoadout(detail,onChange,ed)});
    this.mods.push({key:'rivals',title:'Rivals of Valeria',
      applied:()=>!!ed.menuMods?.enabledIn('rivals'),changed:()=>!!ed.menuMods?.dirtyIn('rivals'),
      render:(detail,onChange)=>renderRivals(detail,ed.menuMods,ed,onChange)});
    this.mods.push({key:'class-experience',title:classExperienceTitle,
      applied:()=>!!ed.menuMods?.enabledIn('class-experience'),
      changed:()=>!!ed.menuMods?.dirtyIn('class-experience'),
      render:(detail,onChange)=>renderClassLevels(detail,ed.menuMods,ed,onChange)});
    this.mods.push({key:'bug-fixes',title:'Bug Fixes',
      applied:()=>!!ed.menuMods?.enabledIn('bug-fixes'),
      changed:()=>!!ed.menuMods?.dirtyIn('bug-fixes'),
      render:(detail,onChange)=>ed.menuMods.renderBugFixes(detail,onChange,ed)});
    this.mods.push({key:'misc',title:'Miscellaneous',
      applied:()=>!!ed.menuMods?.enabledIn('misc'),
      changed:()=>!!ed.menuMods?.dirtyIn('misc'),
      render:(detail,onChange)=>ed.menuMods.renderMisc(detail,onChange,ed)});
    this.mods.push(this.classChange('modPreparation','Mod Preparation'));
    this.mods.push({key:'equipment-set-bonuses',title:'Equipment Mods',
      applied:()=>!!ed.menuMods&&(!!ed.menuMods.value.equipmentSetBonuses||ed.menuMods.enabledIn('equipment')),
      changed:()=>!!ed.menuMods&&(ed.menuMods.setsDirty||ed.menuMods.dirtyIn('equipment')||['equipmentSetBonuses','equipmentSetFreeSkills'].some(
        key=>!!ed.menuMods.value[key]!==!!JSON.parse(ed.menuMods.original)[key])),
      render:(detail,onChange)=>renderEquipmentSetBonuses(detail,ed.menuMods,ed,onChange)});
    this.mods.push(this.classChange('specialClassChange','Special Characters Can Change Class'));
    this.mods.push(this.weaponMod('proficiencyII','Proficiency II'));
    this.mods.push(this.weaponMod('throwReborn','Throw Reborn'));
    this.mods.push(this.weaponMod('rougesReborn','Rouges Reborn'));
    this.mods.push({
      key: 'rush', title: 'Rush Mode',
      applied: () => !!ed.menuMods?.value.rushMode,
      changed: () => !!ed.menuMods?.dirtyIn('rush'),
      render: (detail, onChange) => this.renderRush(detail, onChange),
    });
    this.mods.push({
      key: 'multiplayer', title: 'Multiplayer',
      applied: () => !!ed.menuMods?.value.multiplayer,
      changed: () => !!ed.menuMods?.dirtyIn('multiplayer'),
      render: (detail, onChange) => this.renderMultiplayer(detail, onChange),
    });
    this.mods.push({
      key: 'versus', title: 'Versus Mode',
      applied: () => !!ed.menuMods?.value.versusEnabled,
      changed: () => !!ed.menuMods?.dirtyIn('versus'),
      render: (detail, onChange) => this.renderVersus(detail, onChange),
    });
    this.mods.push({key:'hard-mode',title:'Hard Mode',
      applied:()=>!!ed.menuMods?.value.enemyArcherRange||!!ed.menuMods?.value.enemyLevelScaling||ed.menuMods?.enemyLoadoutsEnabled||ed.menuMods?.startingCardsEnabled('enemyStartingCards')||ed.menuMods?.statusEnabled(true)||ed.menuMods?.overworldEncountersEnabled,
      changed:()=>!!ed.menuMods&&(!!ed.menuMods.value.enemyArcherRange!==!!JSON.parse(ed.menuMods.original).enemyArcherRange||ed.menuMods.startingCardsChanged('enemyStartingCards')||ed.menuMods.statusChanged(true)||ed.menuMods.enemyLevelsChanged||ed.menuMods.enemyLoadoutsChanged||ed.menuMods.overworldEncountersChanged),
      render:(detail,onChange)=>ed.menuMods.renderHardMode(detail,onChange,ed)});
    this.mods.push({key:'cheats',title:'Cheats',
      applied:()=>ed.menuMods?.cheatsEnabled,
      changed:()=>ed.menuMods?.cheatsChanged,
      render:(detail,onChange)=>ed.menuMods.renderCheats(detail,onChange,ed)});
    if(ed.pspSpells)this.mods.push({key:'psp-spells',title:'PSP Restoration',applied:()=>ed.pspSpells.enabled||!!ed.menuMods?.value.pspActionSkills||!!ed.menuMods?.value.pspResourceSkills||!!ed.menuMods?.value.pspSupportSkills||!!ed.menuMods?.value.pspLoremasterSkills||!!ed.menuMods?.value.pspAugmentSkills||!!ed.menuMods?.value.pspResistSkills,changed:()=>ed.pspSpells.dirty||ed.battleChanged()&&ed.pspSpells.count>0,render:(detail,onChange)=>ed.pspSpells.render(detail,onChange)});
    this.mods.push({key:'random-battles',title:'PSP Random Battles',
      applied:()=>!!ed.menuMods?.enabledIn('random-battles'),
      changed:()=>!!ed.menuMods?.dirtyIn('random-battles'),
      render:(detail,onChange)=>renderRandomBattles(detail,ed.menuMods,ed,onChange)});
  }

  /** The AI table (battle data entry 27) as it is now. */
  aiTable() { return parseXlce(this.ed.dat.pakd.entries[AI_ENTRY].data); }

  ensureStatusProfiles() {
    const table = this.aiTable();
    if (table.count < STOCK_AI_ROWS) throw new Error('The game’s original AI profiles are missing.');
    const firstMissing = table.count - STOCK_AI_ROWS;
    const rows = BEHAVIOURS.slice(firstMissing).map(preset => behaviourRow(table, preset));
    for (const row of rows) this.ed.appendEntryRow(AI_ENTRY, row);
  }

  pendingAIPlusUndo(mods) {
    if (!mods) return null;
    const saved = JSON.parse(mods.original);
    if (saved.aiStatus || saved.aiStatusAll || saved.aiChoices) return null;
    const table = this.aiTable();
    const count = this.ed.originalEntries[AI_ENTRY].count;
    if (count < STOCK_AI_ROWS || table.count < count) return null;
    if (table.count > count && (this.ed.ctx.battleEditsPending?.() || this.ed.entryEdits?.size)) return null;
    const trap = mods.value.trapAiProfile;
    const dropTrap = trap >= count && trap < table.count && trap !== saved.trapAiProfile;
    for (let id = count; id < table.count; id++) {
      const preset = dropTrap && id === trap ? TRAP_BEHAVIOUR : BEHAVIOURS[id - STOCK_AI_ROWS];
      if (!preset || !behaviourRow(table, preset).every((byte, offset) => byte === table.row(id)[offset])) return null;
    }
    return {count, saved, dropTrap};
  }

  undoPendingAIPlus(mods, {count, saved, dropTrap}) {
    const ed = this.ed;
    while (this.aiTable().count > count) ed.dropEntryRow(AI_ENTRY);
    const keys = ['aiStatus', 'aiStatusAll', 'aiChoices', 'aiPlusProfiles', 'aiPlusReplacements'];
    if (dropTrap) keys.push('trapAiProfile', 'trapAiEnabled');
    for (const key of keys) {
      if (Object.hasOwn(saved, key)) mods.value[key] = saved[key];
      else delete mods.value[key];
    }
    ed.ctx.tables?.()?.updateProjectOptions(mods);
  }

  statusBehaviours() {
    const ed = this.ed;
    const mods = ed.menuMods;
    const profilesPresent = () => this.aiTable().count >= STOCK_AI_ROWS + BEHAVIOURS.length;
    const profilesRequested = () => profilesPresent() || mods?.value.aiPlusProfiles === 'add';
    const scoringEnabled = () => !!(mods?.value.aiStatus || mods?.value.aiStatusAll || mods?.value.aiChoices);
    const removing = () => mods?.value.aiPlusProfiles === 'remove';
    return {
      key: 'status-ai',
      title: 'AI Plus',
      applied: () => !removing() && profilesRequested() && scoringEnabled(),
      changed: () => this.aiTable().count !== ed.originalEntries[AI_ENTRY].count || !!mods?.dirtyIn('ai'),
      render: (detail, onChange) => {
        const pendingUndo = removing() ? null : this.pendingAIPlusUndo(mods);
        const hasPendingProfiles = !!pendingUndo && this.aiTable().count > pendingUndo.count;
        const checked = !removing() && (scoringEnabled() || hasPendingProfiles);
        const partial = checked && !(profilesRequested() && scoringEnabled());
        const canRemove = this.aiTable().count <= STOCK_AI_ROWS + BEHAVIOURS.length;
        const blocked = !mods?.info.project ? 'Open a project to configure AI Plus.' :
          !mods.supported ? 'Restart the editor server to enable AI Plus.' :
          !checked ? mods.saved?.error : '';
        const undoHelp = pendingUndo?.dropTrap ? 'Turning it off also discards the unsaved Trap AI preset.' :
          !pendingUndo && !canRemove ? 'Turning it off disables status scoring and preserves existing profiles.' : '';
        detail.innerHTML = `
          <div class="data-head"><div>
            <h1>${esc(uiText('AI Plus'))}</h1>
            <label class="menu-mod-option">
              <input type="checkbox" data-ai-plus ${checked?'checked':''} ${blocked||ed.ctx.readOnly?.()?'disabled':''}>
              <span><b>Enable AI Plus</b><small>Adds the Support and Ailments profiles and fixes how they evaluate buffs and status ailments. ${esc(undoHelp)}</small></span>
            </label>
            ${blocked?`<p class="hint warn">${esc(blocked)}</p>`:''}
            <p class="hint">${removing()?'Save and apply to remove Support and Ailments.':'Save and apply to update the game.'}</p>
          </div></div>
          <div class="mod-details"></div>`;
        const toggle = detail.querySelector('[data-ai-plus]');
        toggle.indeterminate = partial;
        toggle.onchange = async () => {
          if (blocked || ed.ctx.readOnly?.()) return;
          toggle.disabled = true;
          try {
            if (toggle.checked) {
              this.ensureStatusProfiles();
              if (removing()) mods.restoreAIPlusProfiles();
              if (!scoringEnabled()) mods.value.aiStatus = true;
            } else if (pendingUndo) {
              const current = this.pendingAIPlusUndo(mods);
              if (!current) throw new Error('The pending AI profiles changed. Reopen AI Plus to review them.');
              this.undoPendingAIPlus(mods, current);
              onChange();
              ed.ctx.setStatus('Undid the pending AI Plus change.');
              return;
            } else if (canRemove) {
              if (!await this.removeAIPlus(mods)) return;
            } else {
              Object.assign(mods.value, {aiStatus: false, aiStatusAll: false, aiChoices: false});
            }
            onChange();
            ed.ctx.setStatus('Use Save to keep the AI Plus change.');
          } catch (error) {
            ed.ctx.toast(error.message, true);
          } finally {
            toggle.checked = checked;
            toggle.indeterminate = partial;
            toggle.disabled = false;
          }
        };
        const options = detail.querySelector('.mod-details');
        mods?.renderOptions(options,onChange,ed,'ai');
        this.renderTrapAI(options,onChange);
      },
    };
  }

  async removeAIPlus(mods) {
    const dialog = document.createElement('dialog');
    dialog.className = 'project-dialog';
    dialog.innerHTML = `<form method="dialog">
      <h2>Remove AI Plus</h2>
      <p>Choose what to do with battle units and saved Versus fighters assigned to Support or Ailments.</p>
      <label><input type="checkbox" name="reassign" checked> Use replacement AI profiles</label>
      <fieldset>
        <label class="field">Support (Buff) <select name="support" aria-label="Replacement for Support"></select></label>
        <label class="field">Ailments (Debuff) <select name="ailments" aria-label="Replacement for Ailments"></select></label>
      </fieldset>
      <p class="hint">Affected battles use the replacements after you apply the project. Saved Versus teams use them when you queue a fight.</p>
      <p class="hint warn">If you changed the weights of Support or Ailments, those profiles leave the game too. Weights edited in this project stay saved with it and return if you add AI Plus again.</p>
      <div class="pd-actions"><button value="cancel" class="ghost">Cancel</button><button value="remove" class="primary">Remove AI Plus</button></div>
    </form>`;
    const table = this.aiTable();
    const labels = aiLabels(table).filter(({id}) => id > 0 && id < STOCK_AI_ROWS && table.row(id).some(Boolean));
    const defaults = mods.value.aiPlusReplacements ?? AI_PLUS_REMOVAL_DEFAULTS;
    const selects = [...dialog.querySelectorAll('select')];
    for (const [index, select] of selects.entries()) {
      select.replaceChildren(...labels.map(({id, name}) => new Option(`#${id} · ${name}`, id)));
      select.value = String(defaults[index]);
    }
    const reassign = dialog.querySelector('input');
    reassign.onchange = () => { dialog.querySelector('fieldset').disabled = !reassign.checked; };
    document.body.append(dialog);
    dialog.showModal();
    await new Promise(resolve => dialog.addEventListener('close', resolve, { once: true }));
    const confirmed = dialog.returnValue === 'remove';
    if (confirmed) mods.removeAIPlus(reassign.checked ? selects.map(select => Number(select.value)) : []);
    dialog.remove();
    return confirmed;
  }

  renderTrapAI(detail, onChange) {
    const ed = this.ed, mods = ed.menuMods;
    const table = this.aiTable(), id = mods?.value.trapAiProfile ?? 0;
    const first = STOCK_AI_ROWS + BEHAVIOURS.length;
    const added = id >= first && id < table.count;
    const enabled = added && mods.value.trapAiEnabled !== false;
    const aiPlusQueued = mods?.value.aiPlusProfiles === 'add';
    const blocked = !mods?.info.project ? 'Open a project to configure Trap AI.' :
      mods.info.trapAiVersion < 2 || !mods.info.trapAiVersion ? 'Restart the editor server to use this toggle.' :
      !added && (mods.value.aiPlusProfiles === 'remove' || (table.count < first && !aiPlusQueued))
        ? 'Select Enable AI Plus above to make the preset available.' :
      !added && table.count > 255 ? 'All AI profile slots are occupied.' : '';
    const section = document.createElement('section');
    section.innerHTML = `<h3>Trap AI</h3>
      <label class="menu-mod-option">
        <input type="checkbox" data-trap-ai ${enabled?'checked':''} ${blocked||ed.ctx.readOnly?.()?'disabled':''}>
        <span><b>Enable Trap AI preset</b><small>Prioritizes Booby Trap on valid ground near opponents. Units need the skill equipped and enough MP.</small></span>
      </label>
      <p class="hint">${blocked || (added
        ? `Assign Trap AI (#${id}) in Battles → AI behaviour. Turning it off keeps that profile and its assignments. Save and apply to update trap scoring.`
        : 'You can save and apply AI Plus and the Trap AI preset together.')}</p>
      ${!blocked && !mods.value.rougesReborn
        ? '<p class="hint">Enable Rouges Reborn to activate Booby Trap scoring in game.</p>' : ''}`;
    detail.append(section);
    const toggle = section.querySelector('[data-trap-ai]');
    toggle.onchange = () => {
      if (blocked || ed.ctx.readOnly?.()) return;
      if (toggle.checked && !added) {
        try {
          if (aiPlusQueued) this.ensureStatusProfiles();
          const latest = this.aiTable();
          if (latest.count < first || latest.count > 255) throw new Error('No AI profile slot is available for Trap AI.');
          const row = behaviourRow(latest, TRAP_BEHAVIOUR);
          mods.value.trapAiProfile = ed.appendEntryRow(AI_ENTRY, row);
          ed.ctx.tables?.()?.updateProjectOptions(mods);
        } catch (error) {
          toggle.checked = false;
          ed.ctx.toast(error.message, true);
          return;
        }
      }
      mods.value.trapAiEnabled = toggle.checked;
      onChange();
    };
  }

  classChange(key,title) {
    const options=this.ed.menuMods;
    return {key,title,applied:()=>!!options?.value[key],
      changed:()=>!!options&&(!!options.value[key]!==!!JSON.parse(options.original)[key]||
          (key==='modPreparation'&&(options.groupsDirty||options.spellSetsDirty||options.skillSetsDirty||options.equipmentPermissionsDirty))||
        (key==='specialClassChange'&&['advancedBeastFamilies','genericSpecialRecruitment'].some(
          field=>!!options.value[field]!==!!JSON.parse(options.original)[field]))),
      render:(detail,onChange)=>options.renderClassChange(detail,onChange,this.ed,key,title)};
  }

  weaponMod(key,title) {
    const options=this.ed.menuMods;
    return {key,title,applied:()=>!!options?.value[key],
      changed:()=>{
        if (!options) return false;
        const saved = JSON.parse(options.original);
        const balance = key === 'rougesReborn' ? 'rogueBalance' : key === 'throwReborn' ? 'throwFinisherBalance' : null;
        return !!options.value[key] !== !!saved[key] ||
          balance !== null && JSON.stringify(options.value[balance]) !== JSON.stringify(saved[balance]);
      },
      render:(detail,onChange)=>options.renderWeaponMod(detail,onChange,this.ed,key,title)};
  }

  renderRush(detail, onChange) {
    const mods = this.ed.menuMods;
    const enabled = !!mods?.value.rushMode;
    const reason = !mods?.info.rushModeVersion ? 'Restart the updated editor to use Rush Mode.'
      : !mods.info.expandedBattlesSupported ? 'Requires Steam 1.0.8.0.'
      : this.ed.ctx.readOnly?.() ? 'This project is read-only.'
      : !enabled && mods.value.versusEnabled ? 'Turn off the AI tournament mod in Versus Mode first.' : '';
    detail.innerHTML = `<div class="data-head"><div>
      <h1>Rush Mode</h1>
      <p>A run through random battles with an army that starts with one random unit. Choose each battle from three, take one of three rewards after every victory, and see how far you get.</p>
      <label><input type="checkbox" data-rush-enable ${enabled ? 'checked' : ''}
        ${reason ? 'disabled' : ''}> Enable Rush Mode</label>
      <p class="hint">${reason || (mods.info.project ? 'Save and apply the project, then restart Reborn.' : 'Close the game and save, then start Reborn.')}</p>
      <h2>Where to find it</h2>
      <p>The title menu gets two new rows. <b>Rush</b> starts a casual run that you can save and load as you like. <b>Iron Mode</b> keeps a single save that you cannot go back on, and a lost battle ends the run.</p>
      <h2>During a run</h2>
      <p>Between battles you can visit the shops, Deneb’s Emporium, the Palace of the Dead for a challenge with a prize, and the Chaos Gate for traits. Withdraw saves the run and returns to the title menu, where Continue Run picks it up again.</p>
      <h2>Rush Options</h2>
      <p>The Rush and Iron Mode menus on the title screen have their own options for rivals, throwing units, enemy AI and more. They only count during a run, whatever this project uses for the story.</p>
      <h2>Saves and other mods</h2>
      <p>Runs have their own save files, whose names begin with RUSH or IRON. Your story saves are not touched. Other mods in this project that change battles, classes or equipment also apply during a run.</p>
      <p class="hint">Rush Mode’s own screens are in English.</p>
    </div></div>`;
    detail.querySelector('[data-rush-enable]').onchange = event => {
      mods.value.rushMode = event.target.checked;
      onChange();
    };
  }

  renderMultiplayer(detail, onChange) {
    const mods = this.ed.menuMods;
    const enabled = !!mods?.value.multiplayer;
    const reason = !mods?.info.multiplayerVersion ? 'Restart the updated editor to use Multiplayer.'
      : !mods.info.expandedBattlesSupported ? 'Requires Steam 1.0.8.0.'
      : !mods.info.project ? 'Open or create a project first.'
      : this.ed.ctx.readOnly?.() ? 'This project is read-only.'
      : mods.saved?.versusLegacy ? 'Choose a project without a built-in Training fight.'
      : mods.value.versusEnabled ? 'Turn off the AI tournament mod in Versus Mode first.' : '';
    detail.innerHTML = `<div class="data-head"><div>
      <h1>Multiplayer</h1>
      <p>Play together on one PC with up to four players. Player 1 can use the keyboard and mouse. Other players use XInput controllers.</p>
      <label><input type="checkbox" data-multiplayer-enable ${enabled ? 'checked' : ''}
        ${reason ? 'disabled' : ''}> Enable local multiplayer</label>
      <p class="hint">${reason || 'Save and apply the project, then restart Reborn. The editor builds the menu artwork from your game installation.'}</p>
      <h2>Co-op</h2>
      <p>Open Multiplayer below AI in formation. Assign by Tile splits the board. Highlight a unit and press 1–4 to change its player.</p>
      <h2>Versus and Command Swap</h2>
      <p>Open Settings on the world map to choose teams, player count or Free-for-All. Choose Versus beside Training to draft armies from your roster. Command Swap lets you control the enemy in a regular battle.</p>
      <p class="hint">Use a separate save and finish battles in one sitting. Multiplayer enables the expanded battle limit. A disconnected player gets AI cover.</p>
    </div></div>`;
    detail.querySelector('[data-multiplayer-enable]').onchange = event => {
      mods.value.multiplayer = event.target.checked;
      onChange();
    };
  }

  renderVersus(detail, onChange) {
    const mods = this.ed.menuMods;
    const supported = mods?.info.versusModsVersion && mods.info.expandedBattlesSupported;
    const writable = !!mods?.info.project && !this.ed.ctx.readOnly?.();
    const enabled = !!mods?.value.versusEnabled;
    const pending = mods?.dirtyIn('versus');
    const ready = supported && mods?.savedVersusEnabled;
    detail.innerHTML = `<div class="data-head"><div>
      <h1>${esc(uiText('Versus Mode'))}</h1>
      <p>Watch two AI-controlled teams fight at Almorica Castle. Import fighters from saves, assign AI profiles, or generate themed teams for single matches and tournaments.</p>
      <label><input type="checkbox" data-versus-enable ${enabled ? 'checked' : ''}
        ${!supported || !writable || mods.saved?.versusLegacy || mods.value.multiplayer ? 'disabled' : ''}> ${esc(uiText('Enable Versus Mode'))}</label>
      <p class="hint">${!supported ? 'Requires Steam 1.0.8.0.'
        : !mods.info.project ? 'Open or create a project to enable Versus.'
        : mods.saved?.versusLegacy ? 'This project includes a built-in Training fight.'
        : mods.value.multiplayer ? 'Turn off Multiplayer before enabling AI tournaments.'
        : pending ? 'Save the project, then apply it and restart the game.'
        : !enabled ? 'Turn on Versus Mode and save the project to open Versus.'
        : 'Use the Versus button in the top bar to set up matches. Expanded Battle Limit supports 24 vs 24 fights and 30 vs 30 tournaments.'}</p>
      <div class="data-actions"><button type="button" data-versus-open ${ready ? '' : 'disabled'}>${esc(uiText('Open Versus'))}</button></div>
    </div></div>`;
    detail.querySelector('[data-versus-enable]').onchange = event => {
      mods.value.versusEnabled = event.target.checked;
      onChange();
    };
    detail.querySelector('[data-versus-open]').onclick = () => document.getElementById('versus-btn').click();
  }

  renderList(list, selected, onSelect) {
    list.innerHTML = '';
    this.mods.forEach((m, i) => {
      const b = document.createElement('button');
      b.className = `data-item${i === selected ? ' active' : ''}`;
      b.dataset.index = String(i);
      b.dataset.mod = m.key;
      b.style.gridTemplateColumns = 'minmax(0, 1fr) auto';
      b.innerHTML = `<span class="data-name">${esc(uiText(m.title))}${m.changed() ? ' <span class="dirty">●</span>' : ''}</span><span class="picker-id">${esc(uiText(m.applied() ? 'on' : 'off'))}</span>`;
      b.onclick = () => onSelect(i);
      list.append(b);
    });
  }

  renderDetail(detail, i, onChange) {
    const m = this.mods[i];
    if(m.render){m.render(detail,onChange);return;}
    const on = m.applied();
    const canApply = !(m.applyDisabled?.() ?? on) && !this.ed.ctx.readOnly?.();
    detail.innerHTML = `
      <div class="data-head">
        <div>
          <h1>${esc(uiText(m.title))}</h1>
          <div class="meta">Integrated mod · ${on ? 'applied' : 'not applied'} · saved with the game data (battle_data_release.dat)</div>
          ${m.summary ? `<p class="mod-summary">${esc(m.summary)}</p>` : ''}
          <p class="hint warn">${esc(m.untested ?? 'Not tested in game yet: check a few special characters in different classes (sprite, skills, equipment) before relying on it.')}</p>
          <div class="data-actions">
            ${canApply ? `<button id="mod-apply">${esc(m.applyLabel?.() ?? 'Apply')}</button>` : ''}
            <button id="mod-undo" class="ghost" ${!this.ed.ctx.readOnly?.() && (m.undoChanged?.() ?? m.changed()) ? '' : 'disabled'}>${esc(m.undoLabel ?? 'Undo')}</button>
          </div>
          ${m.undoHint?.() ? `<p class="hint">${esc(m.undoHint())}</p>` : ''}
          ${m.ready?.() ? `<p class="hint">${esc(m.ready())}</p>` : ''}
        </div>
      </div>`;
    if(m.controls){const controls=document.createElement('div');controls.className='mod-details';detail.append(controls);m.controls(controls,onChange);}
    const guard = () => {
      if (!this.ed.ctx.readOnly?.()) return true;
      this.ed.ctx.toast('Read-only mode: start the server without --readonly to edit.', true);
      return false;
    };
    const progress = (text) => this.ed.ctx.setStatus(text);
    const apply = detail.querySelector('#mod-apply');
    if (apply) apply.onclick = async (e) => {
      if (!guard()) return;
      e.target.disabled = true;
      try {
        await m.apply(progress);
        this.ed.ctx.setStatus(`Applied: ${m.title}`);
      } catch (err) {
        console.error(err);
        this.ed.ctx.toast(err.message, true);
      }
      onChange();
    };
    detail.querySelector('#mod-undo').onclick = async () => { if (guard() && await m.undo()) onChange(); };
  }
}
