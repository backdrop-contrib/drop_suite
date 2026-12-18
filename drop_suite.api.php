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
 * Asked by drop_suite_project_access(). If any module returns FALSE the
 * operation is denied, even for people with "administer projects" (a module
 * that hides projects decides who is let through); otherwise, if any returns
 * TRUE it is allowed; if all return NULL, Drop Suite's own rules apply
 * (administrators may do everything; view and create with "access
 * projects"; update and delete for the project's creator).
 *
 * Project lists are separate: they run queries. Hide projects there with
 * hook_query_drop_project_access_alter() (see "Query tags for access").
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
 * Query tags for access.
 *
 * Queries that list tickets or projects for a person carry a tag, so one
 * hook_query_TAG_alter() can limit them to what the person may see. Views on
 * these entities get the tags from Entity Plus.
 *
 * - drop_ticket_access: user-facing queries on {drop_ticket} (lists, the
 *   kanban board, the dashboard, a project's tickets, the API). Alter every
 *   alias of the table; see drop_teams_query_drop_ticket_access_alter().
 * - drop_project_access: lists of {drop_project}, including every project
 *   picker (drop_suite_project_options()).
 *
 * Tag only queries that show a person ticket or project data. Leave out
 * internal ones (cron, inbound email, counters, admin tools).
 */

/**
 * @} End of "addtogroup hooks".
 */
