// Reborn scene viewer descriptions. VM instruction sizes and actor binding use the original native table.
const labels = new Map([
  [11, 'Use fixed dialogue speed (likely)'], [12, 'Restore player dialogue speed (likely)'],
  [15, 'Queue a page in the lower dialogue box'], [16, 'Queue a page in the upper dialogue box'],
  [17, 'Offset the lower dialogue box'], [18, 'Offset the upper dialogue box'],
  [21, 'Choose lower dialogue portrait side (likely)'], [22, 'Choose upper dialogue portrait side (likely)'],
  [39, 'Wait for lower dialogue (likely)'], [40, 'Wait for upper dialogue (likely)'],
  [41, 'Advance lower dialogue page (likely)'], [42, 'Advance upper dialogue page (likely)'],
  [43, 'Close both dialogue boxes and wait'], [44, 'Close both dialogue boxes and wait'],
  [45, 'Close lower dialogue box and wait'], [46, 'Close upper dialogue box and wait'],
  [72, 'Wait for all actor animations'], [78, 'Restore all battle units’ standing poses'],
  [124, 'Create and bind a scene actor (likely)'], [125, 'Bind script to unit'],
  [126, 'Bind script to scene slot (likely)'], [128, 'Bind script to triggering unit (likely)'],
  [129, 'Bind script to deployed unit by party order (likely)'], [132, 'Create all scene actors (likely)'],
  [133, 'Remove all scene actors (likely)'], [134, 'Check whether the bound unit is present'],
  [135, 'Change actor portrait'], [144, 'Change bound actor portrait'],
  [153, 'Show units on selected sides'], [154, 'Hide units on selected sides'],
  [185, 'Fade out music'], [186, 'Wait for music fade'], [187, 'Play scene sound'], [188, 'Play scene sound with fade'],
  [191, 'Fade out sound'], [192, 'Play sound by ID'], [218, 'Hold up item'], [219, 'Bound unit holds up item'],
  [224, 'Remove unit from battle (likely)'], [225, 'Remove unit from battle (likely)'], [226, 'Remove unit from battle (likely)'],
  [232, 'Play map object animation (likely)'], [234, 'Wait for map object animation'],
  [236, 'Clear glowing tile panels'], [237, 'Copy tile shading (likely)'], [238, 'Restore tile shading (likely)'],
  [239, 'Keep effect slot when skipping scene'], [241, 'Load effect by ID'], [243, 'Load secondary effect'],
  [244, 'Load story effect'], [245, 'Load story effect variant'], [246, 'Wait for effect to load (likely)'],
  [247, 'Play effect'], [248, 'Aim effect at unit (likely)'], [249, 'Aim effect at unit (likely)'],
  [250, 'Aim effect at tile (likely)'], [251, 'Place effect on tile'], [252, 'Signal effect'],
  [253, 'Wait for effect to finish'], [254, 'Clear effect slot'], [255, 'Clear all effect slots'],
  [256, 'Add target to effect (likely)'], [257, 'Stop effect (likely)'],
  [264, 'Set weather type (likely)'], [265, 'Change weather intensity (likely)'],
  [203, 'Show widescreen bars'], [204, 'Remove widescreen bars'],
  [207, 'Unit sounds for all actors (0 mute, 1 unmute, likely)'], [208, 'Unit sounds for selected actor (0 mute, 1 unmute, likely)'],
  [209, 'Unit sounds for bound actor (0 mute, 1 unmute, likely)'], [267, 'Wait for weather change (likely)'],
  [327, 'Set weather strength immediately (likely)'], [285, 'Fade a sound group (partly understood)'],
  [310, 'Dialogue box setting (partly understood)'], [320, 'Picture drawing setting (partly understood)'],
  [325, 'Shorten a command wait (partly understood)'], [316, 'Check player option (partly understood)'],
  [277, 'Add target to effect (likely)'], [309, 'Wait for dialogue boxes to open (likely)'],
  [311, 'Change music volume'], [312, 'Wait according to voice language'], [313, 'Play localized voice line'],
  [315, 'Check whether voices are enabled'], [326, 'Select music after scene (likely)'],
]);

export function sceneCommandLabel(step) {
  const label = labels.get(step.native);
  return label ? label + ' (#' + step.native + ')' : step.name;
}

