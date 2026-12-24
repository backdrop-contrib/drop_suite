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

/**
 * @defgroup drop_suite_public_functions Functions other projects may call
 * @{
 * Drop Suite functions that separate projects, such as Drop Tickets, rely on.
 *
 * Treat these as public: keep their names, arguments and return values
 * compatible. When one has to change, add an optional argument or a new
 * function, and keep the old one working. Each is documented where it is
 * defined, in drop_suite.module.
 *
 * Projects:
 * - drop_suite_project_options(): active projects for a select list.
 * - drop_suite_project_access(): whether a person may view, create, update or
 *   delete a project.
 * - drop_suite_project_form(): the project form. Projects add fields to it with
 *   hook_form_FORM_ID_alter().
 *
 * Priorities:
 * - drop_suite_priority_labels() and drop_suite_priority_class().
 *
 * Links, and where people land after an action:
 * - drop_suite_return_link_options(), drop_suite_cancel_link() and
 *   drop_suite_modal_link_options().
 *
 * Page sections and names:
 * - drop_suite_section_prefix(), drop_suite_section_suffix() and
 *   drop_suite_profile_name_link().
 *
 * Emoji reactions:
 * - drop_suite_reaction_emojis(), drop_suite_render_reactions(),
 *   drop_suite_reactions_attached() and
 *   drop_suite_format_reactions_response().
 *
 * Review marks:
 * - drop_suite_review_get(), drop_suite_review_toggle() and
 *   drop_suite_review_clear().
 *
 * Installation:
 * - drop_suite_grant_admin_permissions().
 *
 * The {drop_project} table and the drop_project entity are shared as well. Drop
 * Tickets adds the prefix and ticket_counter columns to it.
 * @}
 */
