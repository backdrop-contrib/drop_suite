<?php
/**
 * @file
 * Hooks provided by Drop Suite.
 *
 * Only some of Drop Suite's hooks are documented here so far; the others are
 * described in style-guide.md (navigation, settings) and in the code that
 * invokes them.
 */

/**
 * @addtogroup hooks
 * @{
 */

/**
 * Allows or denies an operation on a project.
 *
 * Asked by drop_suite_project_access() for everyone except people with
 * "administer projects", who may always do everything. If any module
 * returns FALSE the operation is denied; otherwise, if any returns TRUE it
 * is allowed; if all return NULL, Drop Suite's own rules apply (view and
 * create with "access projects"; update and delete for the project's
 * creator).
 *
 * @param string $op
 *   The operation: 'view', 'create', 'update' or 'delete'.
 * @param DropProject|null $project
 *   The project, or NULL for 'create' and list pages.
 * @param object $account
 *   The person asking.
 *
 * @return bool|null
 *   TRUE to allow, FALSE to deny, NULL to leave the decision to others.
 */
function hook_drop_project_access($op, $project, $account) {
  // Let a project's managers edit it.
  if ($op === 'update' && $project && mymodule_is_manager($project->pid, $account)) {
    return TRUE;
  }
  return NULL;
}

/**
 * @} End of "addtogroup hooks".
 */
