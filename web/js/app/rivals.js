// The backend owns the defaults and ranges for both saved projects and previews.
export function renderRivals(detail,mods,ed,onChange){
  const limits=mods.info.rivalLimits, value=mods.value;
  if(!limits){detail.textContent='Restart the editor with the Rivals build to use these settings.';return}
  const defaults=()=>Object.fromEntries(Object.entries(limits).map(([k,v])=>[k,v[0]]));
  const supported=mods.supported&&mods.info.expandedBattlesSupported&&mods.info.project;
  const blocked=!supported||mods.saved?.error||ed.ctx.readOnly?.();
  const everywhere={"story":95,"scaled":95,"random":100,"cast":10,"extras":3,"returnChance":95,"doubleChance":40,"thirdChance":25,"gap":0,"rest":1,"recovery":85};
  const rules=value.rivalRules={...defaults(),...value.rivalRules};
  detail.innerHTML=`<section class="rv-panel">
    <style>
      .rv-panel{max-width:1100px;margin:0;padding:4px 0 20px;line-height:1.5}
      .rv-panel header,.rv-panel .rv-section{border:1px solid #728ba042;border-radius:9px;padding:0 18px;margin-bottom:9px}
      .rv-panel header{padding:16px 18px;background:linear-gradient(112deg,#42332766,#84653914 69%,transparent);border-color:#b9975a66}
      .rv-panel h2,.rv-panel h3{margin:0 0 5px;color:#edcf97;letter-spacing:.02em}
      .rv-panel h3{font-size:14px}
      .rv-panel p{margin:0 0 10px;color:#bac6d0;font-size:13px;max-width:80ch}
      .rv-panel summary{cursor:pointer;color:#edcf97;font-weight:600;padding:13px 0}
      .rv-panel summary:hover{color:#ffe9c1}
      .rv-panel summary:focus-visible{outline:2px solid #edcf97;outline-offset:2px}
      .rv-panel summary small{margin-left:10px;font-weight:400;display:inline-block;color:#bac6d0}
      .rv-panel .rv-section[open]{padding-bottom:15px}
      .rv-panel .rv-section[open]>summary{border-bottom:1px solid #728ba033;margin-bottom:12px}
      .rv-panel .rv-section details{border-top:1px solid #728ba033}
      .rv-panel .rv-section details[open]{padding-bottom:8px}
      .rv-panel .rv-section .rv-warning{color:#e5b383}
      .rv-panel .rv-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(360px,100%),1fr));gap:15px 26px}
      .rv-panel article{min-width:0}
      .rv-panel label{display:flex;gap:9px;align-items:center;min-height:37px;font-size:14px;cursor:pointer}
      .rv-panel .rv-number{border-top:1px solid #728ba022;flex-wrap:wrap;justify-content:space-between}
      .rv-panel .rv-number span{display:flex;align-items:center;gap:5px;min-width:91px;margin-left:auto}
      .rv-panel input[type=number]{width:66px;text-align:right;padding:4px 5px}
      .rv-panel input[type=checkbox]{accent-color:#dfbd7d}
      .rv-panel .rv-book select{max-width:100%;padding:5px;margin:8px 8px 8px 0}
      .rv-panel .rv-person{border-top:1px solid #728ba042;margin-top:10px;padding:9px 0}
      .rv-panel .rv-person strong{color:#f0cf93;font-size:16px}
      .rv-panel .rv-person span{display:inline-block;background:#36414c;border-radius:5px;margin:0 7px 3px 0;padding:2px 8px}
      .rv-panel .rv-person span[hidden]{display:none}
      .rv-panel footer{display:flex;gap:12px;flex-wrap:wrap;align-items:center;justify-content:space-between}
      .rv-panel output{color:#edcf97;font-size:13px}
      .rv-omit [data-list]{max-height:280px;overflow:auto;scrollbar-gutter:stable}
      .rv-omit .rv-stage{display:flex;align-items:center;gap:14px;border-top:1px solid #728ba033;padding:9px 0}
      .rv-omit .rv-stage>div{flex:1;min-width:0;overflow-wrap:anywhere}
      .rv-omit .rv-stage small{display:block;color:#acbecd}
      .rv-omit .rv-stage b{min-width:66px;font-size:13px;color:#edcf97}
      .rv-omit input[type=search]{width:100%;padding:8px;margin-bottom:8px}
      .rv-omit button{min-width:80px}
    </style>
    <header><h2>Rivals of Valeria</h2>
    <p>An enemy you defeat may return in a later battle. Adjust how often you meet rivals here, or leave the details to unfold in play.</p>
    <p>Back up your saves and keep a separate slot. Saving with Rivals disabled can erase your rivalry history.</p>
    <output></output></header>
    <details class="rv-section"><summary>Encounter chances <small data-rates></small></summary>
      <label><input type="checkbox" data-key="rivals"> Enable Rivals of Valeria</label>
      <label><input type="checkbox" data-everywhere> Rivals Everywhere</label>
      <p>Keep up to 10 recurring rivals, with a 95% encounter roll in story and scaled battles and 100% in restored PSP encounters. Eligible rivals and space are still required. Turning this off restores the default encounter, roster and new rivalry settings. Your omitted battles stay unchanged.</p>
      <p>Tracking starts after the three tutorial battles, once you receive your first troops. Tynemouth Hill is the first eligible story battle. If you’re already past the tutorial, tracking starts with your next eligible battle.</p>
      <p>Training and tournament battles are excluded. A first return can take several victories.</p>
      <div data-rates-fields></div>
    </details>
    <details class="rv-section"><summary>Rival limits and frequency</summary><div data-frequency></div></details>
    <details class="rv-section"><summary>After a defeat</summary>
      <p>Each group of outcomes adds up to 100%. Raising one chance beyond the available share reduces the other.</p>
      <div data-survival></div>
      <h3>After a spell defeat</h3>
      <label class="rv-number">Chance to gain a special trait after a spell defeat<span><input type="number" min="0" max="100" step="1" data-shared placeholder="Mixed">%</span></label>
      <p data-shared-note></p>
    </details>
    <details class="rv-section"><summary>Dialogue and project settings</summary>
      <label><input data-key="lines" type="checkbox">Show rivals’ battle dialogue</label>
      <div data-trial></div>
      <p>Restore all Rivals settings for this project, including the omitted battles list. Rival history in your saves stays intact.</p>
      <button type="button" data-reset>Restore defaults</button>
    </details>
    <details class="rv-section"><summary>Advanced settings <small class="rv-warning">Reveals possible outcomes</small></summary>
      <p>Open only the categories you want to fine-tune. Each change applies to this project.</p>
      <div data-advanced></div>
      <details><summary>Dialogue and rewards</summary>
        <label><input data-key="expressiveUndead" type="checkbox">Give Skeletons and Zombies fuller dialogue</label>
    <p>Returning rivals can speak when they take the field, retreat or fall. Skeletons and Zombies usually manage only groans and broken words. Enable fuller dialogue to hear more of their former selves. Victory leaves a rival’s fate a mystery. Inspect their RIVAL badge when you meet again to see what changed.</p>
    <p>Returning rivals train their weapon skills up to their battle level, capped at rank 40, and learn eligible finishing moves. Each weapon tier adds five levels to gear selection. At level 50 a tier can still improve the weapon within its family. Rivals keep the original weapon if no upgrade fits.</p>
    <p><strong>Weapon tier +1 and +2</strong> guarantee a drop of the selected weapon on defeat. Undead rivals drop it only when exorcised. Rivals who escape or remain Stilled keep their gear.</p>
    <p>The first eligible battle uses its original lineup and recruitment rules. Only defeated generic enemies qualify. Recruits, guests, commanders and defeats undone with Chariot are excluded. Victory can add at most one new rival to your save.</p>
        <p>In Unit Details, use Help on the RIVAL badge to see earned traits. A companion’s badge identifies its owner.</p>
      </details>
    </details>
    <details class="rv-section rv-book"><summary>Rival history <small class="rv-warning">Reveals save details</small></summary>
      <p>Reading a save reveals which rivals survived and the traits they earned.</p>
      <button type="button" data-load>Read local saves</button>
      <div class="rv-results" aria-live="polite"></div>
    </details>
  </section>`;
  const panel=detail.querySelector('.rv-panel');
  const output=panel.querySelector('output');
  const shared=panel.querySelector('[data-shared]');
  const linked=['windChance','waterChance','fireChance','earthChance','lightningChance','iceChance','lightChance','pumpkinChance'];
  const preset=panel.querySelector('[data-everywhere]');
  const presetKeys=Object.keys(everywhere);
  preset.onchange=()=>{
    const rates=preset.checked?everywhere:defaults();
    for(const key of presetKeys){
      rules[key]=rates[key];
      panel.querySelector('[data-key="'+key+'"]').value=rules[key];
    }
    report();onChange({keepDetail:true});
  };
  function report(){
    preset.disabled=!!blocked||!value.rivals;
    preset.checked=presetKeys.every(key=>rules[key]===everywhere[key]);
    for(const status of panel.querySelectorAll('[data-rival-seat]')){
      status.hidden=Number(status.dataset.rivalSeat)<=rules.cast
    }
    output.textContent=!supported?'Open a Steam 1.0.8.0 project with the Rivals loader.':value.versusEnabled?'Paused while tournament mode is active.':
      !value.rivals?'Off · Open Encounter chances to enable Rivals.':(rules.test?'Test mode':'Enabled for this project');
    panel.querySelector('[data-rates]').textContent='Story '+rules.story+'% · Scaled '+rules.scaled+'% · PSP '+rules.random+'%';
    panel.querySelector('[data-hint]').textContent=(100-rules.startStone-rules.startSilent)+'% speak before falling';
    panel.querySelector('[data-final]').textContent=(100-rules.finalStone-rules.apparent)+'% die permanently';
    const mixed=linked.some(key=>rules[key]!==rules[linked[0]]);
    shared.value=mixed?'':rules[linked[0]];
    panel.querySelector('[data-shared-note]').textContent=(mixed?'Mixed rates are in use. ':'')+
      'Enter a percentage to set all eight elemental chances together. Use Advanced settings to change them individually.';
  }
  function addFields(parent,fields){
    for(const [key,label] of Object.entries(fields)){
      const [,min,max]=limits[key];
      const row=document.createElement('label');
      row.className='rv-number';
      row.innerHTML=label+'<span><input data-key="'+key+'" type="number" min="'+min+'" max="'+max+'" step="1">'+(max===100?'%':'')+'</span>';
      parent.append(row)
    }
  }
  function section(parent,[title,note,fields]){
    const box=document.createElement('article');
    box.innerHTML='<h3>'+title+'</h3><p>'+note+'</p>';
    addFields(box,fields);
    parent.append(box)
  }
  section(panel.querySelector('[data-rates-fields]'),['Appearance rates','Each new battle rolls once, even after a retreat. Chariot and suspend keep the same lineup. Rivals need room and a safe tile to enter.',{story:'Story and fixed battles',scaled:'Scaled battles',random:'Restored PSP encounters',gap:'Battles between appearances'}]);
  section(panel.querySelector('[data-frequency]'),['Familiar faces','Choose 3 recurring rivals for frequent rematches or 5 for more variety. A campaign can remember up to 10. Lowering the limit puts higher slots on hold until you raise it again. Up to 3 rivals can fight together. A third arrival requires a successful second roll.',{cast:'Recurring rivals per campaign',extras:'Rivals per battle',returnChance:'Return when a new rival is possible',doubleChance:'Second rival',thirdChance:'Third rival',rest:'Battles before same rival returns'}]);
  const survival=panel.querySelector('[data-survival]');
  section(survival,['A new rivalry','An ordinary enemy can become a rival when defeated. Each defeat gets a random draw among eligible enemies still in play. Only one can be chosen per victory. The soldier keeps their ordinary name and has no badge.',{recovery:'Chance the chosen soldier becomes a rival'}]);
  section(survival,['The first defeat','A Shift Stone escape or parting words earn a place in the Warren Report. A silent fall stays secret until the soldier returns.',{startStone:'Speak and use a Shift Stone',startSilent:'Fall silently'}]);
  survival.insertAdjacentHTML('beforeend','<p data-hint aria-live="polite"></p>');
  section(survival,['A returning rival','These chances apply on a killing blow. The report lists a fallen rival as dead until seen again. An escape keeps them on the living list. Stilling and exorcism follow their own rules.',{finalStone:'Escape by Shift Stone',apparent:'Fall and return later'}]);
  survival.insertAdjacentHTML('beforeend','<p data-final aria-live="polite"></p>');
  for(const [title,sections] of [
    ['Post-defeat traits',[
      ['Elemental returns','Windbound grants permanent Float to a grounded survivor. Sodden grants Aquaveil and two or three aquatic attacks. Emberlung grants Flame Breath. The Cairn grants lasting Fortified and Steadfast. The Lodestar can Stun with weapons and Lightning spells. Thin Ice blocks one physical hit each turn and can Slow a melee attacker. The Pilgrim protects and heals allies. Pumpkinhead requires a human rival and a free legendary slot.',{
        windChance:'Windbound after Air magic',earthChance:'The Cairn after Earth magic',
        lightningChance:'The Lodestar after Lightning magic',waterChance:'Sodden after Water magic',
        fireChance:'Emberlung after Fire magic',iceChance:'Thin Ice after Ice magic',
        lightChance:'The Pilgrim after Light magic',pumpkinChance:'Pumpkinhead after Dark magic'
      }],
      ['Other returns','Bitter Blood grants Poison-bringer if poison dealt the final damage. Its chance is independent of elemental returns. A survivor can earn one trait per battle.',{poisonChance:'Bitter Blood after poison damage',stepChance:'The Last Step after a fatal fall',woundChance:'The Old Wound after a finisher',saddleChance:'The Empty Saddle after losing a beast'}]
    ]],
    ['Survival and special returns',[
      ['Trait rarity','A surviving rival can earn one change per victory. Ordinary legendary traits require five meetings. Transformations can occur from the second meeting.',{intermediate:'Intermediate trait',legend:'Legendary trait'}],
      ['Undead returns','After surviving a fall, a human rival can rise as a Skeleton or Ghost. While undead they can survive any number of Stillings. Exorcism ends the rivalry. Set the Divine Knight chance to zero to keep them undead.',{undeadChance:'Rise undead after recovery'}],
      ['Legendary transformations','After a surviving rival falls, one roll can change their form. Human casters can return as Liches. A Stilled Skeleton or Ghost can rise as a Divine Knight. Each path uses the single legendary slot. For a caster felled by Dark magic, the Pumpkinhead chance under Elemental returns takes priority if the total exceeds 100%.',{lichChance:'Lich after a caster falls',divineChance:'Divine Knight after Stilling'}]
    ]],
    ['Arrivals and retreats',[
      ['Reinforcements','A lone rival can arrive late. With several rivals, roll first for an empty opening. Otherwise one group starts, then roll for a second and, only if both start, a third. Each remaining group waits one extra turn. Companions arrive together where the terrain allows.',{waveChance:'Lone rival arrives late',hiddenChance:'All groups arrive late',pairStart:'Second starts if first starts',trioStart:'Third starts if two start',waveWait:'Turns before first reinforcement'}],
      ['Mid-map arrivals','With safe options in both locations, the default is 75% edge and 25% mid-map. Each mid-map group rolls separately for smoke or teleport. Ninja groups always use smoke. If the chosen route is blocked, the group tries the other route.',{interiorChance:'Mid-map chance with a clear edge',smokeChance:'Smoke chance (remainder teleport)'}],
      ['Retreats','Wounded rivals decide once per battle whether to flee. Runners must reach an edge. Companions follow on their own turns, on foot or by Shift Stone. Shadows and ordinary undead serving a Necromancer or Lich stay to fight. Set the attempt chance to zero to disable wound-based retreats.',{retreatHP:'At or below this HP',retreatChance:'Attempt to retreat',shiftChance:'Use a Shift Stone when fleeing'}]
    ]],
    ['Companions',[
      ['Companions','A returning rival can bring up to two allies. Ordinary companions can be recruited. Sworn Kin, Beast Kin and Shadow Copies cannot. The second chance is decided once per rival. Leaders take priority, then first and second companions. Set Bring an ally to zero to disable companions.',{companion:'Bring an ally',secondCompanion:'Second companion per paired rival',bondChance:'Bring survivor or replacement',rareCompanion:'Rare ally on first pairing'}],
      ['Warlocks and Witches','Roll once for a Pumpkinhead when a new pair forms. By default, 80% bring a conventional Golem, 10% a Pumpkinhead and 10% a Cyclops. A second ally gives no extra roll. Existing bonds are kept.',{warlockPumpkin:'Pumpkinhead on first pairing'}],
      ['Travelling companions','Unspecialized rivals can travel with a comrade suited to their trade, from a fellow Dragoon to a Lamia Matriarch. The remaining rolls choose Familiars. Beast Tamers, Necromancers, Liches, Warlocks and Witches draw from their own pools.',{retainerChance:'Comrade or hunting partner'}],
      ['After a companion falls','A Beast Tamer may find a rarer beast of the same family. If that roll fails, the rival may pay a necromancer to raise a fallen beast, dragon or comrade under its old name. Recruited companions never trigger either event. A lost Divine Knight leaves a Faerie and a lost Lich leaves a Skeleton.',{beastUpgrade:'Rare beast after a death',raiseCompanion:'Raise an eligible fallen companion'}],
      ['Who might return?','Necromancers and Liches roll equally for Skeleton, Ghost or Zombie before selecting a class. Beast Tamers can bring four common beasts, eight elemental dragons or a Hydra. A lost Gryphon can lead to a Hippogryph, a Cockatrice to a Rukh or Basilisk, an Octopus to a Kraken or Dagon, and a Cyclops to a Spriggan. Some companions can earn a starting card by surviving alongside their owner.',{}]
    ]],
    ['Personality and growth',[
      ['Grudges and fears','A survivor can remember who brought them down. A rival without a motive rolls for Madness, then Assassin, then Vendetta until one succeeds. Fear rolls separately after a defeat by a nonhuman tribe. Memories use no trait slots.',{madnessChance:'Madness',assassinChance:'Assassin',grudgeChance:'Vendetta',fearChance:'Fear the attacker’s tribe'}],
      ['Trait limits','Minor traits cost 1 point, intermediate traits 2 and legendary traits 3. Lowering the limits preserves existing traits. These are separate from equipped skill slots.',{slots:'Earned trait slots',points:'Point budget'}]
    ]],
    ['Legendary traits',[
      ['Beast Kin','Any rival can form a lifelong bond with a Cyclops, Gryphon, Basilisk, Octopus or dragon. Only Necromancers, Liches and undead rivals can also bond with a large zombie. The beast shares combat traits, fights with its own abilities and cannot be recruited or replaced.',{}],
      ['Shadow Copy','A legendary rival can fight beside a shadow in the colors of the Palace of the Dead. It shares the rival\u2019s class and combat traits. You cannot recruit it. Even if you destroy it, the shadow returns with its owner.',{}],
      ['Sworn Kin','Human partners are of the opposite sex. Lizardmen pair with Lamias, Orcs with Gremlins, Hawkmen with Faeries and Skeletons with Ghosts. They share a class even across race restrictions. They share combat traits as the rival grows. You cannot recruit this partner, even with 100% Recruit. If the partner falls, the oath stays in the Legendary slot and no one takes their place.',{}]
    ]]
  ]){
    const group=document.createElement('details');
    group.innerHTML='<summary>'+title+'</summary><div class="rv-grid"></div>';
    for(const item of sections)section(group.querySelector('.rv-grid'),item);
    panel.querySelector('[data-advanced]').append(group)
  }
  if(rules.test)panel.querySelector('[data-trial]').innerHTML='<label><input data-key="test" type="checkbox">Force repeated encounters from an earlier test project</label>';
  shared.disabled=!!blocked;
  shared.onchange=()=>{
    if(!shared.checkValidity()||shared.value===''){report();return}
    for(const key of linked){
      rules[key]=shared.valueAsNumber;
      panel.querySelector('[data-key="'+key+'"]').value=shared.value
    }
    report();onChange({keepDetail:true})
  };
  for(const input of panel.querySelectorAll('input[data-key]')){
    const k=input.dataset.key;
    input.disabled=!!blocked;
    if(k==='rivals')input.checked=value.rivals;
    else if(input.type==='checkbox')input.checked=!!rules[k];
    else input.value=rules[k];
    input.addEventListener('change',()=>{
      if(k==='rivals')value.rivals=input.checked;
      else if(input.type==='checkbox')rules[k]=Number(input.checked);
      else{
        if(!input.checkValidity()||input.value===''){input.value=rules[k];return}
        rules[k]=input.valueAsNumber;
        const partner={startStone:'startSilent',startSilent:'startStone',finalStone:'apparent',apparent:'finalStone'}[k];
        if(partner&&rules[k]+rules[partner]>100){
          rules[partner]=100-rules[k];
          panel.querySelector('[data-key="'+partner+'"]').value=rules[partner]
        }
      }
      report();onChange({keepDetail:true})
    })
  }
  const reset=panel.querySelector('[data-reset]');
  const refresh=panel.querySelector('[data-load]');
  refresh.onclick=()=>loadHistory(panel,refresh);
  reset.disabled=!!blocked;
  reset.onclick=()=>{
    value.rivalRules=defaults();
    if(mods.info.rivalOmissions)value.rivalOmissions=structuredClone(mods.info.rivalOmissions);
    onChange()
  };
  if(mods.info.rivalOmissions)renderOmissions(panel,mods,ed,blocked,onChange);
  report()
}

function renderOmissions(panel,mods,ed,blocked,onChange){
  const settings=mods.value.rivalOmissions, defaults=mods.info.rivalOmissions;
  const box=document.createElement('details');
  box.className='rv-section rv-omit';
  box.innerHTML=`<summary>Omitted battles <small class="rv-warning">Reveals battle names</small></summary>
    <footer><label><input type="checkbox" data-enable>Skip the battles listed below</label>
    <button type="button" data-defaults>Restore default battles</button></footer>
    <p>These battles keep their normal lineups. Rivals cannot appear, send reinforcements or start a new rivalry here. Other fights on the same map are unaffected. Turning this off keeps your list for later. The three opening tutorials always stay excluded.</p>
    <output aria-live="polite"></output>
    <div data-list="selected"></div>
    <details><summary>Add battles</summary>
    <input type="search" aria-label="Find a battle to omit" placeholder="Search by location, character, stage number or roster file">
    <div data-list="available"></div></details>`;
  panel.append(box);
  const titles=new Map([[30,'Vyce · Solo duel'],[42,'Leonar · Chapter 2'],[43,'Leonar · Chapter 2 with guests'],
    [69,'Leonar · Solo duel'],[70,'Leonar · Army battle'],[141,'Dorgalua · Both forms'],[235,'Rodrick · Rescue Warren']]);
  const battles=new Map();
  for(const {stage,titles:labels,names,files,maps} of ed.ctx.rivalBattles()){
    const place=[...labels].join(' / ');
    const title=titles.get(stage)||place||[...maps][0];
    const extra=[titles.has(stage)?place:[...names].slice(0,3).join(', '),...files].filter(Boolean).join(' · ');
    const aliases=stage===235?'roderick':stage===141?'dorgalua dragalua':'';
    const search=[stage,title,extra,...names,...maps,aliases].join(' ').toLowerCase();
    battles.set(stage,{stage,title,extra,search});
  }
  const toggle=box.querySelector('[data-enable]'),reset=box.querySelector('[data-defaults]');
  const search=box.querySelector('input[type=search]'),details=box.querySelector('details');
  const selected=box.querySelector('[data-list=selected]'),available=box.querySelector('[data-list=available]');
  const chosen=new Set(settings.stages);
  toggle.checked=settings.enabled;
  toggle.disabled=reset.disabled=!!blocked;
  function addRow(list,stage,omit){
    const row=document.createElement('div');
    row.className='rv-stage';
    const item=battles.get(stage);
    const id=document.createElement('b'),name=document.createElement('div'),sub=document.createElement('small');
    id.textContent='Stage '+stage;
    name.textContent=item?.title||'Battle data unavailable';
    sub.textContent=item?.extra||'';
    name.append(sub);
    const action=document.createElement('button');
    action.type='button';action.textContent=omit?'Add':'Remove';action.disabled=!!blocked;
    action.setAttribute('aria-label',action.textContent+' stage '+stage+' '+(item?.title||''));
    action.onclick=()=>{if(omit)chosen.add(stage);else chosen.delete(stage);commit()};
    row.append(id,name,action);list.append(row)
  }
  function filter(){
    if(!details.open)return;
    const terms=search.value.trim().toLowerCase().split(/\s+/);
    available.replaceChildren();
    for(const b of battles.values()){
      if(!chosen.has(b.stage)&&terms.every(term=>b.search.includes(term)))addRow(available,b.stage,true)
    }
    if(!available.childElementCount)available.textContent='No matching battles left to add.'
  }
  function refresh(){
    box.querySelector('output').textContent=(settings.enabled?'':'List paused · ')+chosen.size+(chosen.size===1?' battle selected':' battles selected');
    selected.replaceChildren();
    for(const stage of settings.stages)addRow(selected,stage,false);
    filter()
  }
  function commit(){
    settings.enabled=toggle.checked;
    settings.stages=[...chosen].sort((a,b)=>a-b);
    refresh();onChange({keepDetail:true})
  }
  toggle.onchange=commit;
  reset.onclick=()=>{chosen.clear();defaults.stages.forEach(s=>chosen.add(s));commit()};
  details.ontoggle=filter;
  search.oninput=()=>{filter();available.scrollTop=0};
  refresh()
}

async function loadHistory(panel,button,profile=''){
  const view=panel.querySelector('.rv-results');
  const text=(tag,content,parent=view)=>{
    const n=document.createElement(tag);n.textContent=content;parent.append(n);return n
  };
  button.disabled=true;
  view.textContent='Reading saves…';
  try{
    const get=async url=>{
      const res=await fetch(url,{headers:{'X-TOR-Editor':'1'},cache:'no-store'});
      if(!res.ok)throw new Error('Cannot read local saves. Check the Save Editor profile.');
      return res.json()
    };
    const [index,catalog]=await Promise.all([get('/api/save-editor/saves?profile='+encodeURIComponent(profile)),get('/data/rival_catalog.json')]);
    view.replaceChildren();
    if(index.profiles.length>1){
      const profiles=text('select','');
      profiles.setAttribute('aria-label','Save profile');
      for(const id of index.profiles)profiles.add(new Option(id,id,false,id===index.profile));
      profiles.onchange=()=>loadHistory(panel,button,profiles.value)
    }
    const saves=index.saves.filter(s=>s.rivalHistory).sort((a,b)=>b.modified.localeCompare(a.modified));
    if(!saves.length){text('p','No rival history in this profile yet. Save after a qualifying battle, then check again.');return}
    const choose=text('select','');
    choose.setAttribute('aria-label','Save file');
    for(const [i,s] of saves.entries())choose.add(new Option(s.name+'  ·  '+s.modified.replace('T',' '),String(i)));
    const cards=text('div','');
    choose.onchange=()=>{
      cards.replaceChildren();
      const history=saves[Number(choose.value)].rivalHistory;
      if(!history.people.length)text('p','No active rivals in this save.',cards);
      for(const p of history.people){
        const card=text('div','',cards);card.className='rv-person';
        text('strong',p.name+'  ·  '+(p.form?p.form+' ':'')+(catalog.classes[p.job]||'Class '+p.job)+' Lv. '+p.level,card);
        if(p.seat){
          const status=text('span','On hold at this limit · Slot '+p.seat,card);
          status.dataset.rivalSeat=p.seat;
          status.hidden=p.seat<=panel.querySelector('[data-key="cast"]').valueAsNumber
        }
        const notes=[p.meetings+(p.meetings===1?' meeting':' meetings'),'First seen on stage '+p.origin];
        if(p.falls)notes.push('Survived defeat '+p.falls+(p.falls===1?' time':' times'));
        if(p.lastFate)notes.push('Last encounter · '+p.lastFate);
        if(p.former)notes.push('Formerly '+(catalog.classes[p.former]||'class '+p.former));
        if(p.legend)notes.push(p.legend);
        if(p.motive)notes.push(p.motive+(p.mark?' · '+p.mark:''));
        if(p.lastFoe)notes.push('Last defeated by '+p.lastFoe);
        if(p.fear)notes.push('Fears '+p.fear);
        if(p.contracts)notes.push('Contracts fulfilled · '+p.contracts);
        if(p.form==='Skeleton'||p.form==='Ghost')notes.push('Returns until exorcised');
        if(p.allyLabel)notes.push('Companion · '+p.allyLabel+(p.bond?' ('+p.bond+')':''));
        if(p.secondLabel)notes.push('Second companion · '+p.secondLabel+(p.secondBond?' ('+p.secondBond+')':''));
        text('p',notes.join('  ·  '),card);
        const costs={Minor:1,Intermediate:2,Legendary:3};
        const points=p.traits.reduce((total,id)=>total+(costs[catalog.details[id]?.[0]]||0),0);
        const summary=text('details','',card);
        text('summary',p.traits.length+(p.traits.length===1?' trait':' traits')+'  ·  '+points+(points===1?' point':' points'),summary);
        for(const id of p.traits){
          const [tier,detail]=catalog.details[id]||['',''];
          const family=id===194&&['','Fists','Daggers','Swords (1H)','Swords (2H)','Axes','Blades','Spears','Hammers','Clubs','Katana (1H)','Katana (2H)','Cudgels','Staves','Whips','Spellbooks','Instruments','Blowguns','Bows','Crossbows','Fusils','Thrown'][p.woundFamily];
          const native=id===214&&p.ninjutsu?'Waterwalk, Leaping Monkey and '+p.ninjutsu:
            id===211&&p.orb?p.orb:family?family+' · 25% less damage from regular attacks and finishers':detail;
          const badge=text('span',catalog.names[id]||'Trait '+id,card);
          badge.title=tier+'  ·  '+native;
          if(tier==='Legendary')badge.style.color='#ffda83';
          text('div',badge.textContent+'  ·  '+tier+'  ·  '+native,summary)
        }
      }
    };
    choose.onchange()
  }catch(error){view.textContent=error.message}
  finally{button.disabled=false}
}
