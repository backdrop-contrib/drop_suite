<?php
/**
 * @file
 * Moves a site from a module's old name to its new one.
 *
 * Several modules lost their run-together names (droptickets is drop_tickets
 * now). Backdrop runs updates only for modules that are enabled, and on an
 * existing site that is the old name. Each renamed module therefore ships a
 * hidden stand-in with the old name, in modules/OLD_NAME, whose update functions
 * call drop_suite_rename_update().
 *
 * A stand-in needs a function for every update the old module had, plus one
 * more. Before core runs updates, it sets a module's schema version to just
 * before its first pending one. With only the last function, a site that is
 * behind would be marked as up to date and never run what it was missing.
 *
 * Each stand-in describes its rename in an array:
 * - old, new: the module names.
 * - last: the number of the stand-in's last update.
 * - permissions: (optional) old permission names that contain the old name.
 * - tables: (optional) old names of tables that contain the old name.
 * - strings: (optional) other old identifiers that configuration may hold, such
 *   as field formatters and the functions that list a field's allowed values.
 * - css: (optional) names of configuration files whose text holds the module's
 *   CSS classes.
 */

/**
 * Runs one of a stand-in's updates.
 *
 * The first pending update moves the site. Then the renamed module runs its own
 * update with the same number.
 *
 * @param array $rename
 *   The rename, as described at the top of this file.
 * @param int $number
 *   The update number.
 * @param array $sandbox
 *   The update's sandbox.
 *
 * @return string|null
 *   The message to show, if any.
 */
function drop_suite_rename_update(array $rename, $number, &$sandbox) {
  $message = _drop_suite_rename_move_site($rename);
  $function = $rename['new'] . '_update_' . $number;
  if ($number < $rename['last'] && function_exists($function)) {
    $result = $function($sandbox);
    if (!isset($sandbox['#finished']) || $sandbox['#finished'] >= 1) {
      backdrop_set_installed_schema_version($rename['new'], $number);
    }
    $message = trim($message . ' ' . (is_string($result) ? $result : ''));
  }
  if ($number == $rename['last']) {
    // An update in between may have rescanned modules and listed the old name
    // again. Remove it, so it doesn't look installed.
    db_delete('system')
      ->condition('type', 'module')
      ->condition('name', $rename['old'])
      ->execute();
  }
  return $message ? $message : NULL;
}

/**
 * Requirements for a stand-in: never enable it, and finish the upgrade.
 *
 * @param string $old
 *   The old module name.
 * @param string $new
 *   The new module name.
 * @param string $phase
 *   The phase, as for hook_requirements().
 *
 * @return array
 *   Requirements, as for hook_requirements().
 */
function drop_suite_rename_old_requirements($old, $new, $phase) {
  $t = get_t();
  $requirements = array();
  if ($phase === 'install') {
    $requirements[$old] = array(
      'title' => $old,
      'description' => $t('This module only upgrades sites that used the old name. Enable @new instead.', array('@new' => $new)),
      'severity' => REQUIREMENT_ERROR,
    );
  }
  elseif ($phase === 'runtime') {
    $requirements[$old] = array(
      'title' => $new,
      'value' => $t('Upgrade not finished'),
      'description' => $t('Its features are unavailable until the <a href="@url">database updates</a> have run. They move this site from "@old" to "@new".', array(
        '@url' => base_path() . 'core/update.php',
        '@old' => $old,
        '@new' => $new,
      )),
      'severity' => REQUIREMENT_ERROR,
    );
  }
  return $requirements;
}

/**
 * Requirements for a renamed module: don't install it beside the old one.
 *
 * @param string $old
 *   The old module name.
 * @param string $new
 *   The new module name.
 * @param string $phase
 *   The phase, as for hook_requirements().
 *
 * @return array
 *   Requirements, as for hook_requirements().
 */
function drop_suite_rename_new_requirements($old, $new, $phase) {
  $requirements = array();
  if ($phase === 'install' && backdrop_get_installed_schema_version($old, TRUE) != SCHEMA_UNINSTALLED) {
    $t = get_t();
    $requirements[$new . '_old_module'] = array(
      'title' => $new,
      'description' => $t('This site used the older "@old" module. Run <a href="@url">database updates</a> to move it to @new instead of enabling this module.', array(
        '@url' => base_path() . 'core/update.php',
        '@old' => $old,
        '@new' => $new,
      )),
      'severity' => REQUIREMENT_ERROR,
    );
  }
  return $requirements;
}

/**
 * Moves the site to the new name, unless that is done already.
 *
 * Every step can run twice, and the module switch is last, so a run that stops
 * halfway can be started again.
 *
 * @param array $rename
 *   The rename, as described at the top of this file.
 *
 * @return string
 *   A message for the person running updates, or an empty string if the site
 *   had already moved.
 */
function _drop_suite_rename_move_site(array $rename) {
  $old = $rename['old'];
  $new = $rename['new'];

  // Rescan so {system} has a row for the new module.
  $modules = system_rebuild_module_data();
  if (!isset($modules[$new])) {
    throw new BackdropUpdateException(format_string('The @new module was not found.', array('@new' => $new)));
  }

  $rows = db_query("SELECT name, status, schema_version, weight, bootstrap FROM {system} WHERE type = 'module' AND name IN (:names)", array(':names' => array($old, $new)))->fetchAllAssoc('name');
  $extensions = (array) config_get('system.extensions', 'modules');
  if ((int) $rows[$new]->schema_version !== SCHEMA_UNINSTALLED) {
    // The switch replaces the old name in the list of modules, so without it
    // this is a later step of an upgrade that has already moved the site.
    if (!isset($extensions[$old])) {
      return '';
    }
    throw new BackdropUpdateException(format_string('Both @old and @new are installed, so nothing was moved. Restore the backup from before @new was enabled, then run database updates.', array('@old' => $old, '@new' => $new)));
  }

  $changed = _drop_suite_rename_config($rename);

  $names = db_query("SELECT name FROM {state} WHERE name LIKE :prefix", array(':prefix' => db_like($old) . '%'))->fetchCol();
  foreach ($names as $name) {
    if (preg_match('/^' . $old . '(?:[._]|$)/', $name)) {
      state_set($new . substr($name, strlen($old)), state_get($name));
      state_del($name);
    }
  }

  db_update('file_usage')
    ->fields(array('module' => $new))
    ->condition('module', $old)
    ->execute();

  if (!empty($rename['tables'])) {
    foreach ($rename['tables'] as $table) {
      $new_table = str_replace($old, $new, $table);
      if (db_table_exists($table) && !db_table_exists($new_table)) {
        db_rename_table($table, $new_table);
      }
    }
  }

  _drop_suite_rename_switch_module($old, $new, $rows[$old]);

  return t('Moved this site from @old to @new (@count configuration files updated).', array(
    '@old' => $old,
    '@new' => $new,
    '@count' => $changed,
  ));
}

/**
 * Carries configuration over to the new name.
 *
 * @param array $rename
 *   The rename, as described at the top of this file.
 *
 * @return int
 *   How many configuration files changed.
 */
function _drop_suite_rename_config(array $rename) {
  $old = $rename['old'];
  $new = $rename['new'];
  $changed = 0;

  // The module's own files. The old one is deleted only after the new one is
  // written.
  foreach (config_get_names_with_prefix($old . '.') as $old_name) {
    $data = config($old_name)->get();
    unset($data['_config_name']);
    config($new . substr($old_name, strlen($old)))->setData($data)->save();
    config($old_name)->delete();
    $changed++;
  }

  // Everything else that mentions the module: role permissions, layout blocks,
  // field formatters and access rules. Only exact names change, because text
  // that people wrote, and the names of keys and roles, can contain them too.
  $map = array($old => $new);
  foreach (array('permissions', 'strings') as $type) {
    if (!empty($rename[$type])) {
      foreach ($rename[$type] as $string) {
        $map[$string] = str_replace($old, $new, $string);
      }
    }
  }
  foreach (config_get_names_with_prefix('') as $name) {
    // The list of modules changes when the module is switched.
    if ($name === 'system.extensions') {
      continue;
    }
    $config = config($name);
    $data = $config->get();
    if (!is_array($data)) {
      continue;
    }
    $css = !empty($rename['css']) && in_array($name, $rename['css']);
    $renamed = _drop_suite_rename_in_array($data, $map, $old, $new, $css);
    if ($renamed !== $data) {
      $config->setData($renamed)->save();
      $changed++;
    }
  }

  // Forget copies loaded before the move. Otherwise a later update that saves
  // a role or a layout would write the old names back.
  backdrop_static_reset('user_roles');
  backdrop_static_reset('user_access');
  layout_reset_caches();
  field_info_cache_clear();
  return $changed;
}

/**
 * Renames identifiers in configuration keys and values.
 *
 * @param array $data
 *   Configuration data.
 * @param array $map
 *   New names, keyed by old name.
 * @param string $old
 *   The old module name.
 * @param string $new
 *   The new module name.
 * @param bool $css
 *   Whether to rename CSS classes inside text.
 *
 * @return array
 *   The same data with the new names, in the same order.
 */
function _drop_suite_rename_in_array(array $data, array $map, $old, $new, $css) {
  $result = array();
  foreach ($data as $key => $value) {
    if (is_string($key) && isset($map[$key])) {
      $key = $map[$key];
    }
    if (is_array($value)) {
      $value = _drop_suite_rename_in_array($value, $map, $old, $new, $css);
    }
    elseif (is_string($value)) {
      if (isset($map[$value])) {
        $value = $map[$value];
      }
      elseif (preg_match('/^' . $old . ':\w+$/', $value)) {
        // A block: "module:delta".
        $value = $new . substr($value, strlen($old));
      }
      elseif ($css) {
        $value = str_replace($old . '-', str_replace('_', '-', $new) . '-', $value);
      }
    }
    $result[$key] = $value;
  }
  return $result;
}

/**
 * Puts the new module in the old one's place in the list of modules.
 *
 * This doesn't use module_enable(), because that would run install hooks and
 * other modules' "module enabled" hooks, which can grant permissions again that
 * a Site Architect has removed.
 *
 * @param string $old
 *   The old module name.
 * @param string $new
 *   The new module name.
 * @param object $row
 *   The old module's status, schema_version, weight and bootstrap values.
 */
function _drop_suite_rename_switch_module($old, $new, $row) {
  db_update('system')
    ->fields(array(
      'status' => $row->status,
      'schema_version' => $row->schema_version,
      'weight' => $row->weight,
      'bootstrap' => $row->bootstrap,
    ))
    ->condition('type', 'module')
    ->condition('name', $new)
    ->execute();
  db_delete('system')
    ->condition('type', 'module')
    ->condition('name', $old)
    ->execute();

  // Keep the module's position in the list, which is also the load order.
  $config = config('system.extensions');
  $extensions = array();
  foreach ((array) $config->get('modules') as $name => $status) {
    $extensions[$name === $old ? $new : $name] = $status;
  }
  $config->set('modules', $extensions);
  $config->save();

  if ($row->status) {
    backdrop_load('module', $new);
  }
  // Its updates need the install file, even when the module is disabled.
  module_load_install($new);
  system_list_reset();
  module_list(TRUE);
  module_implements_reset();
  backdrop_static_reset('backdrop_autoload');
  backdrop_get_schema(NULL, TRUE);
  entity_info_cache_clear();
  field_info_cache_clear();
}
