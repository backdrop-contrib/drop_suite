<?php
/**
 * @file
 * Contains the CRM "Organizations" field handler.
 */

/**
 * Field handler that lists all of a person's organizations in one cell.
 *
 * The Organization field holds several values. Adding it to an aggregated
 * view (the CRM landing page groups by contact to find the last activity) as
 * an ordinary field repeats the person once per organization. This handler
 * reads the stored values instead, so each person stays on one row, with
 * every organization linked and separated by commas.
 *
 * @ingroup views_field_handlers
 */
class drop_crm_handler_field_organizations extends views_handler_field {

  /**
   * Rendered organization links, keyed by the person's contact id.
   *
   * @var array
   */
  protected $organization_links = array();

  /**
   * {@inheritdoc}
   *
   * Loads the people and their organizations once for the whole result set.
   */
  function pre_render(&$values) {
    parent::pre_render($values);

    $cids = array();
    foreach ($values as $row) {
      $cid = $this->get_value($row);
      if ($cid) {
        $cids[(int) $cid] = (int) $cid;
      }
    }
    if (!$cids) {
      return;
    }

    $people = entity_load('crm_contact', $cids);
    $org_ids = array();
    foreach ($people as $person) {
      foreach ((array) field_get_items('crm_contact', $person, 'field_crm_employer') as $item) {
        if (!empty($item['target_id'])) {
          $org_ids[(int) $item['target_id']] = (int) $item['target_id'];
        }
      }
    }
    $orgs = $org_ids ? entity_load('crm_contact', $org_ids) : array();

    foreach ($people as $cid => $person) {
      $links = array();
      // field_get_items() returns FALSE for an empty field.
      foreach ((array) field_get_items('crm_contact', $person, 'field_crm_employer') as $item) {
        $org_id = !empty($item['target_id']) ? (int) $item['target_id'] : 0;
        if ($org_id && isset($orgs[$org_id]) && !isset($links[$org_id])) {
          $links[$org_id] = l(entity_label('crm_contact', $orgs[$org_id]), 'drop/crm/contact/' . $org_id);
        }
      }
      $this->organization_links[$cid] = implode(', ', $links);
    }
  }

  /**
   * {@inheritdoc}
   */
  function render($values) {
    $cid = (int) $this->get_value($values);
    return isset($this->organization_links[$cid]) ? $this->organization_links[$cid] : '';
  }

}
