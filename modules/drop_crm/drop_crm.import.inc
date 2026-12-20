<?php
/**
 * @file
 * CSV contact import for Drop CRM: upload, map columns, preview, import in
 * batches, results and undo.
 *
 * The flow is one page (drop/crm/import) with three steps: upload a CSV,
 * match its columns to CRM fields, preview what will happen. The import runs
 * in batches and is recorded in {crm_import} and {crm_import_row}, so a whole
 * import can be listed, its skipped rows downloaded, and its contacts removed.
 *
 * One spreadsheet row becomes one contact (person, organization or household)
 * plus contact-method records (email, phone, address, website) and, for a
 * person with an organization column, a link to that organization (found by
 * name, or created).
 */

/** The most rows one file may have. Bigger files are split. */
define('DROP_CRM_IMPORT_MAX_ROWS', 5000);

/** Rows handled by one batch operation. */
define('DROP_CRM_IMPORT_BATCH_SIZE', 25);

// ---------------------------------------------------------------------------
// Targets: what a column can be matched to
// ---------------------------------------------------------------------------

/**
 * Returns the CRM fields a spreadsheet column can be matched to.
 *
 * @return array
 *   Options grouped for a select: group label => (target key => label).
 */
function drop_crm_import_targets() {
  return array(
    (string) t('Name') => array(
      'name'      => t('Full name (or organization name)'),
      'prefix'    => t('Name prefix (Mr., Dr....)'),
      'first'     => t('First name'),
      'middle'    => t('Middle name'),
      'last'      => t('Last name'),
      'suffix'    => t('Name suffix (Jr., III...)'),
      'gender'    => t('Gender'),
      'job_title' => t('Job title'),
      'org'       => t('Organization (employer)'),
      'kind'      => t('Record type (person, organization, household)'),
    ),
    (string) t('Contact details') => array(
      'email'   => t('Email'),
      'email_2' => t('Email (second)'),
      'phone'   => t('Phone'),
      'mobile'  => t('Mobile phone'),
      'phone_2' => t('Phone (second)'),
      'website' => t('Website'),
      'linkedin' => t('LinkedIn address'),
      'twitter' => t('Twitter / X handle'),
    ),
    (string) t('Address') => array(
      'street'   => t('Street address'),
      'street_2' => t('Street address line 2'),
      'city'     => t('City'),
      'state'    => t('State or province'),
      'postal'   => t('Postal code'),
      'country'  => t('Country'),
    ),
    (string) t('Categories') => array(
      'tags'         => t('Tags'),
      'groups'       => t('Groups'),
      'contact_type' => t('Contact type'),
    ),
    (string) t('Privacy') => array(
      'do_not_call'  => t('Do not call (yes/no)'),
      'do_not_email' => t('Do not email (yes/no)'),
      'do_not_mail'  => t('Do not mail (yes/no)'),
      'email_opt_in' => t('Email opt-in (yes/no)'),
    ),
    (string) t('Other') => array(
      'birthday' => t('Birthday'),
      'notes'    => t('Notes (saved as a note on the contact)'),
      'source'   => t('Source'),
    ),
  );
}

/**
 * Returns every target as a flat list: key => label.
 *
 * @return array
 */
function drop_crm_import_target_labels() {
  $labels = array();
  foreach (drop_crm_import_targets() as $group) {
    $labels += $group;
  }
  return $labels;
}

/**
 * Targets that more than one column may be matched to (their values merge).
 *
 * @return array
 */
function drop_crm_import_multi_targets() {
  return array('tags', 'groups', 'contact_type');
}

/**
 * Guesses which target each column is, from the column names.
 *
 * Exact names first ("First Name", "e-mail", "ZIP"), then a few "contains"
 * rules. A target that takes one column is given to the first column that
 * looks like it; later columns with the same name are left unmatched.
 *
 * @param array $headers
 *   The column names, in order.
 *
 * @return array
 *   Column index => target key, or '' for "don't import".
 */
function drop_crm_import_guess_mapping(array $headers) {
  $aliases = array(
    'name'      => array('name', 'fullname', 'contact', 'contactname', 'displayname', 'person', 'organizationname', 'organisationname', 'companyname', 'businessname'),
    'prefix'    => array('salutation', 'prefix', 'nameprefix', 'honorific', 'namesalutation', 'courtesytitle'),
    'suffix'    => array('suffix', 'namesuffix', 'generation'),
    'gender'    => array('gender', 'sex'),
    'first'     => array('firstname', 'first', 'fname', 'givenname', 'forename'),
    'middle'    => array('middlename', 'middle', 'mi', 'middleinitial'),
    'last'      => array('lastname', 'last', 'lname', 'surname', 'familyname'),
    'job_title' => array('jobtitle', 'title', 'position', 'role', 'occupation'),
    'org'       => array('organization', 'organisation', 'company', 'employer', 'org', 'business', 'workplace', 'affiliation'),
    'kind'      => array('type', 'recordtype', 'contactkind', 'kind'),
    'email'     => array('email', 'emailaddress', 'email1', 'primaryemail', 'workemail', 'mail'),
    'email_2'   => array('email2', 'secondemail', 'secondaryemail', 'otheremail', 'personalemail', 'homeemail', 'emailaddress2'),
    'phone'     => array('phone', 'telephone', 'phonenumber', 'tel', 'phone1', 'workphone', 'homephone', 'landline'),
    'mobile'    => array('mobile', 'cell', 'cellphone', 'mobilephone', 'cellular'),
    'phone_2'   => array('phone2', 'secondphone', 'otherphone', 'alternatephone'),
    'website'   => array('website', 'web', 'url', 'site', 'webaddress', 'homepage'),
    'street'    => array('address', 'street', 'streetaddress', 'address1', 'addressline1', 'street1', 'mailingaddress'),
    'street_2'  => array('address2', 'addressline2', 'street2', 'suite', 'apt', 'unit'),
    'city'      => array('city', 'town'),
    'state'     => array('state', 'province', 'stateprovince', 'region', 'st'),
    'postal'    => array('zip', 'zipcode', 'postalcode', 'postcode', 'zippostalcode'),
    'country'   => array('country', 'nation'),
    'tags'      => array('tags', 'tag', 'labels', 'label', 'keywords'),
    'groups'    => array('group', 'groups', 'list', 'lists'),
    'contact_type' => array('contacttype', 'category', 'categories', 'contactcategory'),
    'linkedin'  => array('linkedin', 'linkedinurl', 'linkedinprofile', 'linkedinaddress'),
    'twitter'   => array('twitter', 'twitterhandle', 'twitterusername', 'x', 'xhandle'),
    'birthday'  => array('birthday', 'birthdate', 'dob', 'dateofbirth', 'born'),
    'notes'     => array('notes', 'note', 'comments', 'comment', 'memo', 'remarks'),
    'do_not_call'  => array('donotcall', 'dnc', 'nocalls', 'donotphone'),
    'do_not_email' => array('donotemail', 'noemail', 'emailoptout', 'optout', 'unsubscribed'),
    'do_not_mail'  => array('donotmail', 'nomail', 'donotpostal'),
    'email_opt_in' => array('emailoptin', 'optin', 'optedin', 'subscribed', 'emailsubscribed', 'newslettersubscriber'),
    'source'    => array('source', 'leadsource', 'referral', 'referredby', 'howfound'),
  );
  $contains = array(
    'email' => 'email',
    'phone' => 'phone',
    'zip'   => 'postal',
    'postal' => 'postal',
  );
  $multi = drop_crm_import_multi_targets();

  $mapping = array();
  $used = array();
  foreach ($headers as $i => $header) {
    $key = preg_replace('/[^a-z0-9]/', '', backdrop_strtolower($header));
    $guess = '';
    if ($key !== '') {
      foreach ($aliases as $target => $names) {
        if (in_array($key, $names, TRUE)) {
          $guess = $target;
          break;
        }
      }
      if ($guess === '') {
        foreach ($contains as $needle => $target) {
          if (strpos($key, $needle) !== FALSE) {
            $guess = $target;
            break;
          }
        }
      }
    }
    // A second "Email" column is the second email, and so on.
    if ($guess !== '' && isset($used[$guess]) && !in_array($guess, $multi, TRUE)) {
      $next = array('email' => 'email_2', 'phone' => 'phone_2', 'mobile' => 'phone_2');
      $guess = (isset($next[$guess]) && !isset($used[$next[$guess]])) ? $next[$guess] : '';
    }
    if ($guess !== '') {
      $used[$guess] = TRUE;
    }
    $mapping[$i] = $guess;
  }
  return $mapping;
}

// ---------------------------------------------------------------------------
// Reading the file
// ---------------------------------------------------------------------------

/**
 * Prepares an uploaded file for reading.
 *
 * Makes a clean UTF-8 copy in the temporary folder (a spreadsheet's "CSV"
 * often comes as Windows-1252, or with a byte-order mark), and finds the
 * delimiter: comma, semicolon, tab or pipe.
 *
 * @param string $real_path
 *   Path of the uploaded file.
 *
 * @return array|false
 *   array('path' => ..., 'delimiter' => ...), or FALSE when the file is empty
 *   or can't be copied.
 */
function drop_crm_import_prepare_file($real_path) {
  $contents = @file_get_contents($real_path);
  if ($contents === FALSE) {
    return FALSE;
  }
  if (substr($contents, 0, 3) === "\xEF\xBB\xBF") {
    $contents = substr($contents, 3);
  }
  if (trim($contents) === '') {
    return FALSE;
  }
  if (!mb_check_encoding($contents, 'UTF-8')) {
    $contents = mb_convert_encoding($contents, 'UTF-8', 'Windows-1252');
  }

  // The delimiter is whichever of the usual four turns up most in the header
  // line (a quoted name containing one is rare enough to ignore).
  $lines = preg_split('/\r\n|\r|\n/', $contents, 2);
  $first_line = $lines[0];
  $delimiter = ',';
  $best = 0;
  foreach (array(',', ';', "\t", '|') as $candidate) {
    $count = substr_count($first_line, $candidate);
    if ($count > $best) {
      $best = $count;
      $delimiter = $candidate;
    }
  }

  $uri = file_unmanaged_save_data($contents, 'temporary://crm-import-' . md5(uniqid(mt_rand(), TRUE)) . '.csv', FILE_EXISTS_REPLACE);
  if (!$uri) {
    return FALSE;
  }
  return array('path' => backdrop_realpath($uri), 'delimiter' => $delimiter);
}

/**
 * Reads the column names (the first row) of a prepared file.
 *
 * @param string $path
 *   Path from drop_crm_import_prepare_file().
 * @param string $delimiter
 *   The delimiter.
 *
 * @return array
 *   The names, trimmed; a blank name becomes "Column N".
 */
function drop_crm_import_read_header($path, $delimiter) {
  $handle = fopen($path, 'r');
  if (!$handle) {
    return array();
  }
  $row = fgetcsv($handle, 0, $delimiter, '"', '\\');
  fclose($handle);
  if (!is_array($row)) {
    return array();
  }
  $headers = array();
  foreach ($row as $i => $name) {
    $name = trim((string) $name);
    $headers[$i] = $name !== '' ? $name : t('Column @n', array('@n' => $i + 1));
  }
  return $headers;
}

/**
 * Finds the columns whose name is blank in the file's first row.
 *
 * @param string $path
 *   Path from drop_crm_import_prepare_file().
 * @param string $delimiter
 *   The delimiter.
 *
 * @return array
 *   Column indexes.
 */
function drop_crm_import_blank_header_columns($path, $delimiter) {
  $handle = fopen($path, 'r');
  if (!$handle) {
    return array();
  }
  $row = fgetcsv($handle, 0, $delimiter, '"', '\\');
  fclose($handle);
  $blank = array();
  foreach ((array) $row as $i => $name) {
    if (trim((string) $name) === '') {
      $blank[] = $i;
    }
  }
  return $blank;
}

/**
 * Reads data rows from a prepared file.
 *
 * Blank rows are skipped and not counted. Keys are the row numbers in the
 * file as a spreadsheet shows them (the first data row is 2).
 *
 * @param string $path
 *   Path from drop_crm_import_prepare_file().
 * @param string $delimiter
 *   The delimiter.
 * @param int $offset
 *   How many data rows to skip.
 * @param int|null $limit
 *   The most rows to return, or NULL for all.
 *
 * @return array
 *   Row number => list of cell values.
 */
function drop_crm_import_read_rows($path, $delimiter, $offset = 0, $limit = NULL) {
  $handle = fopen($path, 'r');
  if (!$handle) {
    return array();
  }
  fgetcsv($handle, 0, $delimiter, '"', '\\');
  $rows = array();
  $line = 1;
  $seen = 0;
  while (($row = fgetcsv($handle, 0, $delimiter, '"', '\\')) !== FALSE) {
    $line++;
    if ($row === array(NULL) || !array_filter($row, 'strlen')) {
      continue;
    }
    if ($seen++ < $offset) {
      continue;
    }
    $rows[$line] = $row;
    if ($limit !== NULL && count($rows) >= $limit) {
      break;
    }
  }
  fclose($handle);
  return $rows;
}

/**
 * Counts the data rows (not blank, not the header) in a prepared file.
 *
 * @return int
 */
function drop_crm_import_count_rows($path, $delimiter) {
  $handle = fopen($path, 'r');
  if (!$handle) {
    return 0;
  }
  fgetcsv($handle, 0, $delimiter, '"', '\\');
  $count = 0;
  while (($row = fgetcsv($handle, 0, $delimiter, '"', '\\')) !== FALSE) {
    if ($row !== array(NULL) && array_filter($row, 'strlen')) {
      $count++;
    }
  }
  fclose($handle);
  return $count;
}

// ---------------------------------------------------------------------------
// Yes/no, dates and web addresses in cells
// ---------------------------------------------------------------------------

/**
 * Reads a yes/no cell.
 *
 * @param string $cell
 *   The cell: yes, y, true, 1, x, on, no, n, false, 0, off.
 *
 * @return bool|null
 *   TRUE, FALSE, or NULL when the cell is neither.
 */
function drop_crm_import_parse_yes_no($cell) {
  $value = backdrop_strtolower(trim($cell));
  if (in_array($value, array('yes', 'y', 'true', '1', 'x', 'on', 'checked'), TRUE)) {
    return TRUE;
  }
  if (in_array($value, array('no', 'n', 'false', '0', 'off', 'unchecked'), TRUE)) {
    return FALSE;
  }
  return NULL;
}

/**
 * Reads a date cell into Y-m-d.
 *
 * Accepts 2026-12-31 (any time after it is ignored), 12/31/2026 or
 * 31/12/2026 (also with - or .; the order is a choice), and dates written
 * with a month name and a four-digit year ("Dec 31, 2026"). Words such as
 * "yesterday" are refused. Two-digit years are refused: they are
 * too easy to read wrong.
 *
 * @param string $cell
 *   The cell.
 * @param string $order
 *   mdy (month first) or dmy (day first), for numeric dates with the year last.
 *
 * @return string
 *   The date as Y-m-d, or '' when it is not a date.
 */
function drop_crm_import_parse_date($cell, $order = 'mdy') {
  $cell = trim($cell);
  $y = $m = $d = 0;
  if (preg_match('/^(\d{4})[-\/.](\d{1,2})[-\/.](\d{1,2})(?:[ T].*)?$/', $cell, $p)) {
    list(, $y, $m, $d) = $p;
  }
  elseif (preg_match('/^(\d{1,2})[-\/.](\d{1,2})[-\/.](\d{4})$/', $cell, $p)) {
    $y = $p[3];
    if ($order === 'dmy') {
      $d = $p[1];
      $m = $p[2];
    }
    else {
      $m = $p[1];
      $d = $p[2];
    }
  }
  elseif (preg_match('/\b(jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z]*\b/i', $cell) && preg_match('/\b\d{4}\b/', $cell) && ($time = strtotime($cell . ' UTC')) !== FALSE) {
    list($y, $m, $d) = array_map('intval', explode('-', gmdate('Y-n-j', $time)));
  }
  else {
    return '';
  }
  $y = (int) $y;
  $m = (int) $m;
  $d = (int) $d;
  if ($y < 1900 || $y > (int) date('Y') || !checkdate($m, $d, $y)) {
    return '';
  }
  return sprintf('%04d-%02d-%02d', $y, $m, $d);
}

/**
 * Guesses whether the numeric dates in a file put the day or the month first.
 *
 * Looks at the columns matched to Birthday: a first part above 12 means day
 * first, a second part above 12 means month first; when nothing settles it,
 * month first.
 *
 * @param string $path
 *   The prepared file.
 * @param string $delimiter
 *   The delimiter.
 * @param array $mapping
 *   Column index => target key.
 *
 * @return string
 *   mdy or dmy.
 */
function drop_crm_import_guess_date_order($path, $delimiter, array $mapping) {
  $columns = array_keys($mapping, 'birthday', TRUE);
  if (!$columns) {
    return 'mdy';
  }
  foreach (drop_crm_import_read_rows($path, $delimiter, 0, 300) as $row) {
    foreach ($columns as $i) {
      if (isset($row[$i]) && preg_match('/^(\d{1,2})[-\/.](\d{1,2})[-\/.]\d{4}$/', trim($row[$i]), $p)) {
        if ($p[1] > 12) {
          return 'dmy';
        }
        if ($p[2] > 12) {
          return 'mdy';
        }
      }
    }
  }
  return 'mdy';
}

/**
 * Turns a cell into a web address, adding https:// when it has none.
 *
 * @param string $cell
 *   The cell.
 *
 * @return string
 */
function _drop_crm_import_normalize_url($cell) {
  $cell = trim($cell);
  if ($cell !== '' && !preg_match('#^[a-z][a-z0-9+.-]*://#i', $cell)) {
    $cell = 'https://' . ltrim($cell, '/');
  }
  return $cell;
}

/**
 * Turns a Twitter / X cell (a handle or an address) into a web address.
 *
 * @param string $cell
 *   "@name", "name", or a link.
 *
 * @return string
 *   The address, or '' when the cell does not look like a handle or a link.
 */
function _drop_crm_import_twitter_url($cell) {
  $cell = trim($cell);
  if (strpos($cell, '/') !== FALSE || strpos($cell, '.') !== FALSE) {
    return _drop_crm_import_normalize_url($cell);
  }
  $handle = ltrim($cell, '@');
  return preg_match('/^[A-Za-z0-9_]{1,15}$/', $handle) ? 'https://x.com/' . $handle : '';
}

// ---------------------------------------------------------------------------
// Select-list fields: name prefix, name suffix, gender
// ---------------------------------------------------------------------------

/**
 * Returns the select-list targets and the person fields they fill.
 *
 * @return array
 *   Target key => field name.
 */
function drop_crm_import_list_targets() {
  return array(
    'prefix' => 'field_crm_name_prefix',
    'suffix' => 'field_crm_name_suffix',
    'gender' => 'field_crm_gender',
  );
}

/**
 * Simplifies a value for comparing: lower case, letters and digits only.
 *
 * "Mr.", "MR" and "mr" are all "mr".
 *
 * @param string $value
 *   The text.
 *
 * @return string
 */
function _drop_crm_import_list_key($value) {
  return preg_replace('/[^a-z0-9]/', '', backdrop_strtolower($value));
}

/**
 * Builds the lookups that turn a cell into an allowed value of each select
 * list field, from the field's current settings.
 *
 * A cell matches an allowed value's key or its label, ignoring case and
 * punctuation. Gender also understands F and M.
 *
 * @return array
 *   Target key => (simplified text => allowed value key).
 */
function drop_crm_import_list_lookups() {
  $lookups = array();
  foreach (drop_crm_import_list_targets() as $target => $field_name) {
    $lookups[$target] = array();
    $field = field_info_field($field_name);
    if (!$field || empty($field['settings']['allowed_values'])) {
      continue;
    }
    foreach ($field['settings']['allowed_values'] as $key => $label) {
      $lookups[$target][_drop_crm_import_list_key($label)] = (string) $key;
      $lookups[$target][_drop_crm_import_list_key($key)] = (string) $key;
    }
    if ($target === 'gender') {
      foreach (array('f' => 'female', 'm' => 'male') as $short => $key) {
        if (isset($lookups[$target][$key]) && !isset($lookups[$target][$short])) {
          $lookups[$target][$short] = $lookups[$target][$key];
        }
      }
    }
  }
  // Contact types are terms; a cell matches a term name.
  $lookups['contact_type'] = array();
  if (taxonomy_vocabulary_machine_name_load('contact_types')) {
    $names = db_query("SELECT name FROM {taxonomy_term_data} WHERE vocabulary = 'contact_types'")->fetchCol();
    foreach ($names as $name) {
      $lookups['contact_type'][_drop_crm_import_list_key($name)] = $name;
    }
  }
  return $lookups;
}

/**
 * Adds the import's lookups for the select list fields to its options.
 *
 * Called wherever rows are read, so a value added to a list a moment ago is
 * recognized.
 *
 * @param array $options
 *   The import options.
 *
 * @return array
 *   The options with 'lists' set.
 */
function drop_crm_import_options_with_lists(array $options) {
  $options['lists'] = drop_crm_import_list_lookups();
  return $options;
}

/**
 * Adds values to the allowed values of a select list field.
 *
 * Used when the person importing chose to add values that are not on the
 * list yet. Existing values are never changed or removed.
 *
 * @param string $target
 *   prefix, suffix or gender.
 * @param array $values
 *   The values to add (the key and the label are the same text).
 *
 * @return int
 *   How many were added.
 */
function drop_crm_import_add_list_values($target, array $values) {
  if ($target === 'contact_type') {
    $lookup = drop_crm_import_list_lookups();
    $added = 0;
    foreach ($values as $value) {
      $value = trim($value);
      if ($value !== '' && !isset($lookup['contact_type'][_drop_crm_import_list_key($value)])) {
        entity_create('taxonomy_term', array('name' => $value, 'vocabulary' => 'contact_types'))->save();
        $lookup['contact_type'][_drop_crm_import_list_key($value)] = $value;
        $added++;
      }
    }
    return $added;
  }
  $targets = drop_crm_import_list_targets();
  if (!isset($targets[$target])) {
    return 0;
  }
  $field = field_read_field($targets[$target]);
  if (!$field) {
    return 0;
  }
  $lookup = drop_crm_import_list_lookups();
  $added = 0;
  foreach ($values as $value) {
    $value = trim($value);
    if ($value !== '' && !isset($lookup[$target][_drop_crm_import_list_key($value)]) && !isset($field['settings']['allowed_values'][$value])) {
      $field['settings']['allowed_values'][$value] = $value;
      $added++;
    }
  }
  if ($added) {
    field_update_field($field);
  }
  return $added;
}

// ---------------------------------------------------------------------------
// Turning a row into a contact record (no database access)
// ---------------------------------------------------------------------------

/**
 * Splits a full name into first, middle and last.
 *
 * "Last, First" (a comma) is understood. Otherwise the first word is the
 * first name, the last word the last name, and any words between are middle
 * names. A single word is a first name.
 *
 * @param string $full
 *   The full name.
 *
 * @return array
 *   array('first' => ..., 'middle' => ..., 'last' => ...).
 */
function drop_crm_import_split_name($full) {
  $full = trim(preg_replace('/\s+/', ' ', $full));
  $parts = array('first' => '', 'middle' => '', 'last' => '');
  if ($full === '') {
    return $parts;
  }
  if (strpos($full, ',') !== FALSE) {
    list($last, $rest) = array_map('trim', explode(',', $full, 2));
    $words = $rest === '' ? array() : explode(' ', $rest);
    $parts['last'] = $last;
    $parts['first'] = $words ? array_shift($words) : '';
    $parts['middle'] = implode(' ', $words);
    return $parts;
  }
  $words = explode(' ', $full);
  if (count($words) === 1) {
    $parts['first'] = $words[0];
    return $parts;
  }
  $parts['first'] = array_shift($words);
  $parts['last'] = array_pop($words);
  $parts['middle'] = implode(' ', $words);
  return $parts;
}

/**
 * Turns a "Record type" cell into a contact bundle.
 *
 * @param string $value
 *   The cell, e.g. "Person", "Company", "Family".
 *
 * @return string
 *   crm_person, crm_organization or crm_household; '' when not recognized.
 */
function drop_crm_import_kind_from_text($value) {
  $key = preg_replace('/[^a-z]/', '', backdrop_strtolower($value));
  $map = array(
    'person' => 'crm_person', 'people' => 'crm_person', 'individual' => 'crm_person', 'contact' => 'crm_person',
    'organization' => 'crm_organization', 'organisation' => 'crm_organization', 'org' => 'crm_organization',
    'company' => 'crm_organization', 'business' => 'crm_organization', 'nonprofit' => 'crm_organization',
    'household' => 'crm_household', 'family' => 'crm_household',
  );
  return isset($map[$key]) ? $map[$key] : '';
}

/**
 * Splits a cell that holds several values (tags, email addresses).
 *
 * @param string $cell
 *   The cell.
 * @param string $pattern
 *   A regular expression for the separators.
 *
 * @return array
 *   The non-empty, trimmed values.
 */
function _drop_crm_import_split_cell($cell, $pattern = '/[,;|]/') {
  return array_values(array_filter(array_map('trim', preg_split($pattern, $cell))));
}

/**
 * Builds a contact record from one spreadsheet row. Reads no database.
 *
 * @param array $row
 *   The cells of the row.
 * @param array $mapping
 *   Column index => target key ('' for "don't import").
 * @param array $options
 *   - kind: the bundle used when the row doesn't say (default crm_person).
 *   - tags: tag names added to every row.
 *   - group: group name added to every row.
 *
 * @return array
 *   - kind: crm_person, crm_organization or crm_household.
 *   - first, middle, last, name, job_title, org, website, source.
 *   - emails: valid addresses; the first is the primary one.
 *   - phones: list of array('value' => ..., 'type' => 'phone'|'mobile').
 *   - address: array of street, street_2, city, state, postal, country, or
 *     empty when the row has no address.
 *   - tags, groups, contact_types: names.
 *   - problems: reasons the row can't be imported.
 *   - warnings: things dropped or changed, the row is still imported.
 */
function drop_crm_import_build_record(array $row, array $mapping, array $options) {
  $options += array('kind' => 'crm_person', 'tags' => array(), 'group' => '', 'lists' => array(), 'date_order' => 'mdy');

  // Every non-empty cell, by target.
  $values = array();
  foreach ($mapping as $i => $target) {
    if ($target === '' || $target === NULL) {
      continue;
    }
    $cell = isset($row[$i]) ? trim((string) $row[$i]) : '';
    if ($cell !== '') {
      $values[$target][] = $cell;
    }
  }
  $one = function ($target) use ($values) {
    return isset($values[$target][0]) ? $values[$target][0] : '';
  };

  $record = array(
    'kind' => $options['kind'],
    'prefix' => '', 'suffix' => '', 'gender' => '', 'unknown' => array(),
    'birthday' => '', 'flags' => array(), 'urls' => array(), 'notes' => '',
    'first' => '', 'middle' => '', 'last' => '', 'name' => '',
    'job_title' => '', 'org' => '', 'website' => '', 'source' => '',
    'emails' => array(), 'phones' => array(), 'address' => array(),
    'tags' => array(), 'groups' => array(), 'contact_types' => array(),
    'problems' => array(), 'warnings' => array(),
  );

  if ($one('kind') !== '') {
    $kind = drop_crm_import_kind_from_text($one('kind'));
    if ($kind !== '') {
      $record['kind'] = $kind;
    }
    else {
      $record['warnings'][] = t('Record type "@type" not recognized; used the default.', array('@type' => $one('kind')));
    }
  }

  // Name.
  if ($record['kind'] === 'crm_person') {
    $record['first'] = $one('first');
    $record['middle'] = $one('middle');
    $record['last'] = $one('last');
    if ($record['first'] === '' && $record['last'] === '' && $one('name') !== '') {
      $split = drop_crm_import_split_name($one('name'));
      $record['first'] = $split['first'];
      $record['middle'] = $record['middle'] !== '' ? $record['middle'] : $split['middle'];
      $record['last'] = $split['last'];
    }
    $record['name'] = trim($record['first'] . ' ' . $record['last']);
    $record['job_title'] = $one('job_title');
    $record['org'] = $one('org');

    // Select-list fields take only the values on the list. A cell that is not
    // on it is left out and reported, so the preview can offer to add it.
    $list_labels = array('prefix' => t('Name prefix'), 'suffix' => t('Name suffix'), 'gender' => t('Gender'));
    foreach (array_keys(drop_crm_import_list_targets()) as $target) {
      $cell = $one($target);
      if ($cell === '') {
        continue;
      }
      $lookup = isset($options['lists'][$target]) ? $options['lists'][$target] : array();
      $simple = _drop_crm_import_list_key($cell);
      if ($simple !== '' && isset($lookup[$simple])) {
        $record[$target] = $lookup[$simple];
      }
      else {
        $record['unknown'][$target] = $cell;
        $record['warnings'][] = t('@field "@value" is not in the list of choices; left out.', array('@field' => $list_labels[$target], '@value' => $cell));
      }
    }

    // Birthday: people only.
    if ($one('birthday') !== '') {
      $record['birthday'] = drop_crm_import_parse_date($one('birthday'), $options['date_order']);
      if ($record['birthday'] === '') {
        $record['warnings'][] = t('Birthday "@value" is not a date I can read; left out.', array('@value' => $one('birthday')));
      }
    }
  }
  else {
    $record['name'] = $one('name');
  }
  if ($record['name'] === '') {
    $record['problems'][] = t('No name.');
  }

  // Email addresses: the bad ones are dropped, the rest kept.
  $seen = array();
  foreach (array('email', 'email_2') as $target) {
    if (empty($values[$target])) {
      continue;
    }
    foreach ($values[$target] as $cell) {
      foreach (_drop_crm_import_split_cell($cell, '/[;,\s]+/') as $address) {
        if (!valid_email_address($address)) {
          $record['warnings'][] = t('"@email" is not a valid email address; left out.', array('@email' => $address));
        }
        elseif (!isset($seen[backdrop_strtolower($address)])) {
          $seen[backdrop_strtolower($address)] = TRUE;
          $record['emails'][] = $address;
        }
      }
    }
  }

  // Phones.
  foreach (array('phone' => 'phone', 'mobile' => 'mobile', 'phone_2' => 'phone') as $target => $type) {
    if (!empty($values[$target])) {
      foreach ($values[$target] as $cell) {
        $record['phones'][] = array('value' => $cell, 'type' => $type);
      }
    }
  }

  // Address: only when there is something to locate.
  $address = array();
  foreach (array('street', 'street_2', 'city', 'state', 'postal', 'country') as $part) {
    $address[$part] = $one($part);
  }
  if ($address['street'] !== '' || $address['city'] !== '' || $address['postal'] !== '') {
    $record['address'] = $address;
  }

  $record['website'] = $one('website');
  $record['source'] = $one('source');

  // Web addresses saved as contact methods. An organization's own website is
  // its field; everyone else's is a method, first so it is the primary one.
  if ($record['website'] !== '' && $record['kind'] !== 'crm_organization') {
    $record['urls'][] = array('value' => $record['website'], 'label' => '');
  }
  if ($one('linkedin') !== '') {
    $record['urls'][] = array('value' => _drop_crm_import_normalize_url($one('linkedin')), 'label' => 'LinkedIn');
  }
  if ($one('twitter') !== '') {
    $twitter = _drop_crm_import_twitter_url($one('twitter'));
    if ($twitter !== '') {
      $record['urls'][] = array('value' => $twitter, 'label' => 'Twitter / X');
    }
    else {
      $record['warnings'][] = t('Twitter / X "@value" is not a handle or an address; left out.', array('@value' => $one('twitter')));
    }
  }

  // Privacy flags. A flag is only ever switched on: a "no" or an empty cell
  // leaves the contact as it would be without the column. "Email opt-in" is
  // the other way round: an explicit "no" means do not email.
  $flag_labels = array(
    'do_not_call' => array('do_not_phone', t('Do not call')),
    'do_not_email' => array('do_not_email', t('Do not email')),
    'do_not_mail' => array('do_not_mail', t('Do not mail')),
    'email_opt_in' => array('do_not_email', t('Email opt-in')),
  );
  foreach ($flag_labels as $target => $info) {
    if ($one($target) === '') {
      continue;
    }
    $answer = drop_crm_import_parse_yes_no($one($target));
    if ($answer === NULL) {
      $record['warnings'][] = t('@field "@value" is not yes or no; ignored.', array('@field' => $info[1], '@value' => $one($target)));
    }
    elseif ($target === 'email_opt_in' ? !$answer : $answer) {
      $record['flags'][$info[0]] = 1;
    }
  }

  $record['notes'] = isset($values['notes']) ? trim(implode("\n\n", $values['notes'])) : '';

  // Categories: the column's values plus what is added to every row.
  $tags = $options['tags'];
  foreach (isset($values['tags']) ? $values['tags'] : array() as $cell) {
    $tags = array_merge($tags, _drop_crm_import_split_cell($cell));
  }
  $record['tags'] = _drop_crm_import_unique_names($tags);
  $groups = $options['group'] !== '' ? array($options['group']) : array();
  foreach (isset($values['groups']) ? $values['groups'] : array() as $cell) {
    $groups = array_merge($groups, _drop_crm_import_split_cell($cell));
  }
  $record['groups'] = _drop_crm_import_unique_names($groups);
  $types = array();
  foreach (isset($values['contact_type']) ? $values['contact_type'] : array() as $cell) {
    $types = array_merge($types, _drop_crm_import_split_cell($cell));
  }
  $type_lookup = isset($options['lists']['contact_type']) ? $options['lists']['contact_type'] : array();
  foreach (_drop_crm_import_unique_names($types) as $type) {
    $simple = _drop_crm_import_list_key($type);
    if ($simple !== '' && isset($type_lookup[$simple])) {
      $record['contact_types'][] = $type_lookup[$simple];
    }
    else {
      $record['unknown']['contact_type'][] = $type;
      $record['warnings'][] = t('Contact type "@value" is not in the list of choices; left out.', array('@value' => $type));
    }
  }

  return $record;
}

/**
 * Removes repeated names, ignoring case, keeping the first spelling.
 *
 * @param array $names
 *   The names.
 *
 * @return array
 */
function _drop_crm_import_unique_names(array $names) {
  $unique = array();
  foreach ($names as $name) {
    $name = trim($name);
    if ($name !== '' && !isset($unique[backdrop_strtolower($name)])) {
      $unique[backdrop_strtolower($name)] = $name;
    }
  }
  return array_values($unique);
}

/**
 * Returns the name to show for a record.
 *
 * @param array $record
 *   From drop_crm_import_build_record().
 *
 * @return string
 */
function drop_crm_import_record_label(array $record) {
  return $record['name'] !== '' ? $record['name'] : '—';
}

// ---------------------------------------------------------------------------
// Looking things up
// ---------------------------------------------------------------------------

/**
 * Finds which email addresses already belong to a contact.
 *
 * @param array $emails
 *   Addresses to look for.
 *
 * @return array
 *   Lower-case address => cid of a contact that has it.
 */
function drop_crm_import_existing_emails(array $emails) {
  $lower = array();
  foreach ($emails as $email) {
    $lower[backdrop_strtolower($email)] = TRUE;
  }
  $found = array();
  foreach (array_chunk(array_keys($lower), 200) as $chunk) {
    $result = db_query("SELECT LOWER(value) AS email, MIN(cid) AS cid FROM {crm_contact_method} WHERE type = 'email' AND LOWER(value) IN (:emails) GROUP BY LOWER(value)", array(':emails' => $chunk));
    foreach ($result as $r) {
      $found[$r->email] = (int) $r->cid;
    }
  }
  return $found;
}

/**
 * Returns the ids of taxonomy terms with these names, optionally creating
 * the ones that don't exist.
 *
 * @param string $vocabulary
 *   Vocabulary machine name.
 * @param array $names
 *   Term names, matched ignoring case.
 * @param bool $create
 *   TRUE to create a missing term.
 * @param array $state
 *   The import's running state; 'terms' caches ids, and 'term_log' collects
 *   the terms created so they can be reported.
 *
 * @return array
 *   Term ids found or created.
 */
function drop_crm_import_term_ids($vocabulary, array $names, $create, array &$state) {
  $tids = array();
  foreach ($names as $name) {
    $key = $vocabulary . '|' . backdrop_strtolower($name);
    if (!isset($state['terms'][$key])) {
      $tid = (int) db_query('SELECT tid FROM {taxonomy_term_data} WHERE vocabulary = :v AND LOWER(name) = :n LIMIT 1', array(
        ':v' => $vocabulary,
        ':n' => backdrop_strtolower($name),
      ))->fetchField();
      if (!$tid && $create) {
        // entity_create() gives the term a parent (none); without one it would
        // be missing from the vocabulary's tree and term lists.
        $term = entity_create('taxonomy_term', array('name' => $name, 'vocabulary' => $vocabulary));
        $term->save();
        $tid = (int) $term->tid;
        $state['term_log'][] = array('tid' => $tid, 'name' => $name);
      }
      $state['terms'][$key] = $tid;
    }
    if ($state['terms'][$key]) {
      $tids[] = $state['terms'][$key];
    }
  }
  return $tids;
}

/**
 * Finds an organization by name, or creates it.
 *
 * @param string $name
 *   The organization's name.
 * @param array $state
 *   The import's running state; 'orgs' caches name => cid and 'org_log'
 *   collects organizations created.
 *
 * @return int
 *   The organization's cid.
 */
function drop_crm_import_find_or_create_org($name, array &$state) {
  $key = backdrop_strtolower($name);
  if (isset($state['orgs'][$key])) {
    return $state['orgs'][$key];
  }
  $cid = (int) db_query("SELECT cid FROM {crm_contact} WHERE type = 'crm_organization' AND LOWER(name) = :n LIMIT 1", array(':n' => $key))->fetchField();
  if (!$cid) {
    $org = entity_create('crm_contact', array('type' => 'crm_organization', 'name' => $name, 'status' => 1));
    $org->save();
    $cid = (int) $org->cid;
    $state['org_log'][] = array('cid' => $cid, 'name' => $name);
  }
  $state['orgs'][$key] = $cid;
  return $cid;
}

// ---------------------------------------------------------------------------
// Saving
// ---------------------------------------------------------------------------

/**
 * Sets a single-value text field on an entity.
 */
function _drop_crm_import_set_text($entity, $field_name, $value) {
  if ($value !== '') {
    $entity->{$field_name}[LANGUAGE_NONE][0]['value'] = $value;
  }
}

/**
 * Saves a record as a contact with its contact methods.
 *
 * Call it inside a database transaction: it may create several entities.
 *
 * @param array $record
 *   From drop_crm_import_build_record().
 * @param array $state
 *   The import's running state (see drop_crm_import_term_ids() and
 *   drop_crm_import_find_or_create_org()).
 *
 * @return int
 *   The new contact's cid.
 */
function drop_crm_import_save_record(array $record, array &$state) {
  $contact = entity_create('crm_contact', array('type' => $record['kind']));
  $contact->status = 1;

  if ($record['kind'] === 'crm_person') {
    _drop_crm_import_set_text($contact, 'field_crm_first_name', $record['first']);
    _drop_crm_import_set_text($contact, 'field_crm_middle_name', $record['middle']);
    _drop_crm_import_set_text($contact, 'field_crm_last_name', $record['last']);
    _drop_crm_import_set_text($contact, 'field_crm_job_title', $record['job_title']);
    _drop_crm_import_set_text($contact, 'field_crm_name_prefix', $record['prefix']);
    _drop_crm_import_set_text($contact, 'field_crm_name_suffix', $record['suffix']);
    _drop_crm_import_set_text($contact, 'field_crm_gender', $record['gender']);
    if ($record['birthday'] !== '') {
      $contact->field_crm_birth_date[LANGUAGE_NONE][0]['value'] = $record['birthday'] . 'T00:00:00';
    }
    if ($record['org'] !== '') {
      $contact->field_crm_employer[LANGUAGE_NONE][0]['target_id'] = drop_crm_import_find_or_create_org($record['org'], $state);
    }
  }
  else {
    $contact->name = $record['name'];
    if ($record['kind'] === 'crm_organization') {
      _drop_crm_import_set_text($contact, 'field_crm_website', $record['website']);
    }
  }
  _drop_crm_import_set_text($contact, 'field_crm_source', $record['source']);
  foreach ($record['flags'] as $field_name => $on) {
    $contact->{'field_crm_' . $field_name}[LANGUAGE_NONE][0]['value'] = 1;
  }

  // Tags and groups are created when missing; contact types must already
  // exist (they drive reports), so an unknown one is left out.
  foreach (drop_crm_import_term_ids('drop_tags', $record['tags'], TRUE, $state) as $tid) {
    $contact->field_drop_tags[LANGUAGE_NONE][] = array('tid' => $tid);
  }
  foreach (drop_crm_import_term_ids('crm_groups', $record['groups'], TRUE, $state) as $tid) {
    $contact->field_crm_groups[LANGUAGE_NONE][] = array('tid' => $tid);
  }
  foreach (drop_crm_import_term_ids('contact_types', $record['contact_types'], FALSE, $state) as $tid) {
    $contact->field_contact_type[LANGUAGE_NONE][] = array('tid' => $tid);
  }

  $contact->save();
  $cid = (int) $contact->cid;

  // Contact methods. The first of each kind is the primary one.
  foreach ($record['emails'] as $i => $email) {
    entity_create('crm_contact_method', array(
      'type' => 'email', 'cid' => $cid, 'value' => $email, 'label' => '', 'is_primary' => $i === 0 ? 1 : 0,
    ))->save();
  }
  $phone_seen = FALSE;
  foreach ($record['phones'] as $phone) {
    $method = entity_create('crm_contact_method', array(
      'type' => 'telephone', 'cid' => $cid, 'value' => $phone['value'], 'label' => '', 'is_primary' => $phone_seen ? 0 : 1,
    ));
    $method->field_crm_phone_type[LANGUAGE_NONE][0]['value'] = $phone['type'];
    $method->save();
    $phone_seen = TRUE;
  }
  if ($record['address']) {
    $method = entity_create('crm_contact_method', array(
      'type' => 'address', 'cid' => $cid, 'value' => '', 'label' => '', 'is_primary' => 1,
    ));
    $fields = array(
      'street' => 'field_crm_street', 'street_2' => 'field_crm_street_2', 'city' => 'field_crm_city',
      'state' => 'field_crm_state_province', 'postal' => 'field_crm_postal_code', 'country' => 'field_crm_country',
    );
    foreach ($fields as $part => $field_name) {
      _drop_crm_import_set_text($method, $field_name, $record['address'][$part]);
    }
    $method->save();
  }
  // Web addresses: the first is the primary one.
  foreach ($record['urls'] as $i => $url) {
    entity_create('crm_contact_method', array(
      'type' => 'url', 'cid' => $cid, 'value' => $url['value'], 'label' => $url['label'], 'is_primary' => $i === 0 ? 1 : 0,
    ))->save();
  }

  // Notes become a note activity on the contact.
  if ($record['notes'] !== '') {
    $first_line = trim(strtok($record['notes'], "\n"));
    $activity = entity_create('crm_activity', array(
      'type' => 'note',
      'subject' => truncate_utf8($first_line, 100, TRUE, TRUE),
      'status' => 'completed',
      'activity_date' => REQUEST_TIME,
    ));
    $activity->field_crm_activity_body[LANGUAGE_NONE][0]['value'] = $record['notes'];
    $activity->field_crm_contacts[LANGUAGE_NONE][0]['target_id'] = $cid;
    $activity->save();
    $state['activity_log'][] = array('aid' => (int) $activity->aid, 'cid' => $cid);
  }

  return $cid;
}

/**
 * Records what happened to one row of an import.
 *
 * @param int $import_id
 *   The import.
 * @param int $line
 *   The row number in the file.
 * @param string $result
 *   created, org, term, skipped or error.
 * @param int $cid
 *   The contact (or term) id, or 0.
 * @param string $message
 *   Why, or a warning.
 * @param array|null $data
 *   The original cells, kept for skipped and failed rows.
 */
function drop_crm_import_log_row($import_id, $line, $result, $cid, $message, $data = NULL) {
  db_insert('crm_import_row')
    ->fields(array(
      'import_id' => $import_id,
      'line' => $line,
      'result' => $result,
      'cid' => $cid,
      'message' => $message,
      'data' => $data === NULL ? NULL : backdrop_json_encode(array_values($data)),
    ))
    ->execute();
}

/**
 * Checks a record against the contacts already in the CRM and earlier rows.
 *
 * @param array $record
 *   From drop_crm_import_build_record().
 * @param array $options
 *   The import options; 'duplicates' is 'skip' or 'create'.
 * @param array $existing
 *   Lower-case email => cid, from drop_crm_import_existing_emails().
 * @param array $in_file
 *   Lower-case email => row number of an earlier row of this file. Updated.
 * @param int $line
 *   This row's number.
 *
 * @return string
 *   Why the row is skipped, or '' when it should be imported.
 */
function drop_crm_import_duplicate_reason(array $record, array $options, array $existing, array &$in_file, $line) {
  $reason = '';
  foreach ($record['emails'] as $email) {
    $key = backdrop_strtolower($email);
    if ($reason === '' && $options['duplicates'] === 'skip') {
      if (isset($in_file[$key])) {
        $reason = t('@email is repeated: row @line of this file has it.', array('@email' => $email, '@line' => $in_file[$key]));
      }
      elseif (isset($existing[$key])) {
        $reason = t('@email is already in the CRM (contact @cid).', array('@email' => $email, '@cid' => $existing[$key]));
      }
    }
  }
  if ($reason === '') {
    foreach ($record['emails'] as $email) {
      if (!isset($in_file[backdrop_strtolower($email)])) {
        $in_file[backdrop_strtolower($email)] = $line;
      }
    }
  }
  return (string) $reason;
}

/**
 * Says why a record is a duplicate of a contact in the database, or ''.
 *
 * The match is by email address. When the contact was made by an earlier row
 * of this same import, the reason says so and names that row.
 *
 * @param int $import_id
 *   The running import.
 * @param array $record
 *   From drop_crm_import_build_record().
 *
 * @return string
 */
function drop_crm_import_database_duplicate_reason($import_id, array $record) {
  if (!$record['emails']) {
    return '';
  }
  $existing = drop_crm_import_existing_emails($record['emails']);
  foreach ($record['emails'] as $email) {
    $key = backdrop_strtolower($email);
    if (!isset($existing[$key])) {
      continue;
    }
    $earlier = db_query("SELECT line FROM {crm_import_row} WHERE import_id = :i AND result = 'created' AND cid = :c", array(
      ':i' => $import_id, ':c' => $existing[$key],
    ))->fetchField();
    if ($earlier) {
      return (string) t('@email is repeated: row @line of this file has it.', array('@email' => $email, '@line' => $earlier));
    }
    return (string) t('@email is already in the CRM (contact @cid).', array('@email' => $email, '@cid' => $existing[$key]));
  }
  return '';
}

// ---------------------------------------------------------------------------
// Preview: go through the whole file without saving anything
// ---------------------------------------------------------------------------

/**
 * Works out what an import would do, without saving.
 *
 * @param string $path
 *   The prepared file.
 * @param string $delimiter
 *   The delimiter.
 * @param array $mapping
 *   Column index => target key.
 * @param array $options
 *   The import options.
 *
 * @return array
 *   - total, ok, skipped, error, warnings: counts of rows.
 *   - sample: the first rows as array(line, record, status, notes), status
 *     being ok, skipped or error.
 *   - issues: the first skipped and failed rows as array(line, name, reason).
 */
function drop_crm_import_analyze($path, $delimiter, array $mapping, array $options) {
  $summary = array(
    'total' => 0, 'ok' => 0, 'skipped' => 0, 'error' => 0, 'warnings' => 0,
    'sample' => array(), 'issues' => array(),
    // Values not on a select list: target => (simplified text => array(text, rows)).
    'unknown' => array(),
    // Rows that look shifted: data in unnamed columns, or more cells than names.
    'shifted_rows' => 0, 'unnamed' => array(),
  );
  $blank_columns = drop_crm_import_blank_header_columns($path, $delimiter);
  $header_count = count(drop_crm_import_read_header($path, $delimiter));
  $options = drop_crm_import_options_with_lists($options);
  $in_file = array();
  $offset = 0;
  while ($rows = drop_crm_import_read_rows($path, $delimiter, $offset, 200)) {
    $offset += count($rows);
    $records = array();
    $emails = array();
    foreach ($rows as $line => $row) {
      $records[$line] = drop_crm_import_build_record($row, $mapping, $options);
      $emails = array_merge($emails, $records[$line]['emails']);
    }
    $existing = $emails ? drop_crm_import_existing_emails($emails) : array();

    foreach ($records as $line => $record) {
      $summary['total']++;
      $raw = $rows[$line];
      $shifted = count($raw) > $header_count;
      foreach ($blank_columns as $i) {
        if (isset($raw[$i]) && trim($raw[$i]) !== '') {
          $shifted = TRUE;
          $summary['unnamed'][$i] = t('Column @n', array('@n' => $i + 1));
        }
      }
      if ($shifted) {
        $summary['shifted_rows']++;
      }
      $notes = $record['warnings'];
      if (!$record['problems']) {
        foreach ($record['unknown'] as $target => $cells) {
          foreach ((array) $cells as $cell) {
            $simple = _drop_crm_import_list_key($cell);
            if (!isset($summary['unknown'][$target][$simple])) {
              $summary['unknown'][$target][$simple] = array('text' => $cell, 'rows' => 0);
            }
            $summary['unknown'][$target][$simple]['rows']++;
          }
        }
      }
      if ($record['problems']) {
        $status = 'error';
        $reason = implode(' ', $record['problems']);
      }
      else {
        $reason = drop_crm_import_duplicate_reason($record, $options, $existing, $in_file, $line);
        $status = $reason === '' ? 'ok' : 'skipped';
      }
      $summary[$status]++;
      if ($status === 'ok' && $record['warnings']) {
        $summary['warnings']++;
      }
      if ($status !== 'ok') {
        $notes = array($reason);
        if (count($summary['issues']) < 15) {
          $summary['issues'][] = array('line' => $line, 'name' => drop_crm_import_record_label($record), 'reason' => $reason);
        }
      }
      if (count($summary['sample']) < 10) {
        $summary['sample'][] = array('line' => $line, 'record' => $record, 'status' => $status, 'notes' => $notes);
      }
    }
  }
  return $summary;
}

// ---------------------------------------------------------------------------
// Batch
// ---------------------------------------------------------------------------

/**
 * Starts an import: records it and queues the batch.
 *
 * @param string $filename
 *   The uploaded file's name.
 * @param string $path
 *   The prepared file.
 * @param string $delimiter
 *   The delimiter.
 * @param array $headers
 *   The column names.
 * @param int $total
 *   Rows in the file.
 * @param array $mapping
 *   Column index => target key.
 * @param array $options
 *   The import options.
 *
 * @return int
 *   The import id (its results page is drop/crm/import/ID).
 */
function drop_crm_import_start($filename, $path, $delimiter, array $headers, $total, array $mapping, array $options) {
  global $user;
  $import_id = (int) db_insert('crm_import')
    ->fields(array(
      'uid' => $user->uid,
      'filename' => truncate_utf8($filename, 255),
      'created' => REQUEST_TIME,
      'status' => 'running',
      'total' => $total,
      'headers' => backdrop_json_encode(array_values($headers)),
    ))
    ->execute();

  $batch = array(
    'title' => t('Importing contacts'),
    'operations' => array(),
    'finished' => 'drop_crm_import_batch_finished',
    'file' => backdrop_get_path('module', 'drop_crm') . '/drop_crm.import.inc',
  );
  for ($offset = 0; $offset < $total; $offset += DROP_CRM_IMPORT_BATCH_SIZE) {
    $batch['operations'][] = array('drop_crm_import_batch_op', array(
      $import_id, $path, $delimiter, $offset, DROP_CRM_IMPORT_BATCH_SIZE, $mapping, $options, $total,
    ));
  }
  batch_set($batch);
  return $import_id;
}

/**
 * Batch operation: imports a slice of the file.
 */
function drop_crm_import_batch_op($import_id, $path, $delimiter, $offset, $limit, array $mapping, array $options, $total, &$context) {
  if (!isset($context['results']['import_id'])) {
    $context['results'] = array(
      'import_id' => $import_id,
      'path' => $path,
      'state' => array('orgs' => array(), 'terms' => array(), 'org_log' => array(), 'term_log' => array(), 'activity_log' => array()),
    );
  }
  $state = &$context['results']['state'];

  $options = drop_crm_import_options_with_lists($options);
  $rows = drop_crm_import_read_rows($path, $delimiter, $offset, $limit);
  foreach ($rows as $line => $row) {
    $record = drop_crm_import_build_record($row, $mapping, $options);
    drop_crm_import_process_row($import_id, $line, $row, $record, $options, $state);
  }

  $context['message'] = t('Imported rows @from to @to of @total...', array(
    '@from' => $offset + 1,
    '@to' => min($offset + $limit, $total),
    '@total' => $total,
  ));
}

/**
 * Imports one row: skips it, saves it, or records why it failed.
 */
function drop_crm_import_process_row($import_id, $line, array $row, array $record, array $options, array &$state) {
  if ($record['problems']) {
    drop_crm_import_log_row($import_id, $line, 'error', 0, implode(' ', $record['problems']), $row);
    return;
  }

  // Ask the database just before saving: contacts made by earlier rows of
  // this import are in it, and a row that failed left nothing behind.
  $reason = $options['duplicates'] === 'skip' ? drop_crm_import_database_duplicate_reason($import_id, $record) : '';
  if ($reason !== '') {
    drop_crm_import_log_row($import_id, $line, 'skipped', 0, $reason, $row);
    return;
  }

  // One transaction per row: a row that fails leaves nothing behind. The
  // caches of organizations and terms made during the row are dropped too.
  $before = $state;
  try {
    $transaction = db_transaction();
    $cid = drop_crm_import_save_record($record, $state);
  }
  catch (Throwable $e) {
    if (isset($transaction)) {
      $transaction->rollback();
    }
    $state = $before;
    watchdog('drop_crm', 'CSV import @id, row @line failed: @message', array(
      '@id' => $import_id, '@line' => $line, '@message' => $e->getMessage(),
    ), WATCHDOG_ERROR);
    drop_crm_import_log_row($import_id, $line, 'error', 0, t('Could not be saved: @message', array('@message' => $e->getMessage())), $row);
    return;
  }
  unset($transaction);

  foreach (array_slice($state['org_log'], count($before['org_log'])) as $org) {
    drop_crm_import_log_row($import_id, $line, 'org', $org['cid'], $org['name']);
  }
  foreach (array_slice($state['term_log'], count($before['term_log'])) as $term) {
    drop_crm_import_log_row($import_id, $line, 'term', $term['tid'], $term['name']);
  }
  foreach (array_slice($state['activity_log'], count($before['activity_log'])) as $activity) {
    drop_crm_import_log_row($import_id, $line, 'activity', $activity['aid'], '');
  }
  drop_crm_import_log_row($import_id, $line, 'created', $cid, implode(' ', $record['warnings']));
}

/**
 * Batch finished callback.
 */
function drop_crm_import_batch_finished($success, $results, $operations) {
  if (!empty($results['path'])) {
    file_unmanaged_delete($results['path']);
  }
  if (empty($results['import_id'])) {
    backdrop_set_message(t('The import could not run.'), 'error');
    return;
  }
  db_update('crm_import')
    ->fields(array('status' => 'done'))
    ->condition('import_id', $results['import_id'])
    ->execute();
  if (!$success) {
    backdrop_set_message(t('The import stopped early. The contacts saved so far are listed on this page, and can be removed with Undo.'), 'error');
  }
}

// ---------------------------------------------------------------------------
// The import page: upload, match columns, preview
// ---------------------------------------------------------------------------

/**
 * Sets the title and breadcrumbs of the import pages.
 *
 * @param string $title
 *   The page title.
 * @param array $extra
 *   Further breadcrumb links after "Import contacts".
 */
function _drop_crm_import_page_setup($title, array $extra = array()) {
  backdrop_set_title($title);
  $crumbs = array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(t('CRM'), 'drop/crm'),
  );
  if ($extra) {
    $crumbs[] = l(t('Import contacts'), 'drop/crm/import');
    $crumbs = array_merge($crumbs, $extra);
  }
  backdrop_set_breadcrumb($crumbs);
}

/**
 * Page callback: the import form, and the imports done so far.
 */
function drop_crm_import_page() {
  _drop_crm_import_page_setup(t('Import contacts'));
  $page = array();
  $page['#attached']['css'][] = backdrop_get_path('module', 'drop_crm') . '/drop_crm.import.css';
  $page['form'] = backdrop_get_form('drop_crm_import_form');
  $page['history'] = drop_crm_import_history();
  return $page;
}

/**
 * Form builder: one form, three steps (upload, map, preview).
 */
function drop_crm_import_form($form, &$form_state) {
  $form['#attached']['css'][] = backdrop_get_path('module', 'drop_crm') . '/drop_crm.import.css';
  $form['#attributes']['class'][] = 'crm-import-form';

  $step = isset($form_state['storage']['step']) ? $form_state['storage']['step'] : 'upload';
  if ($step === 'map') {
    return _drop_crm_import_form_map($form, $form_state);
  }
  if ($step === 'preview') {
    return _drop_crm_import_form_preview($form, $form_state);
  }

  $form['intro'] = array(
    '#markup' => '<p class="crm-import-intro">'
      . t('Upload a CSV file of contacts. In Google Sheets or Excel, use <em>File</em>, <em>Download</em> or <em>Save as</em>, then <em>CSV</em>. The first row must hold the column names. Up to @max rows.', array('@max' => number_format(DROP_CRM_IMPORT_MAX_ROWS)))
      . '</p>',
    '#weight' => -10,
  );
  $form['csv_file'] = array(
    '#type' => 'managed_file',
    '#title' => t('CSV file'),
    '#upload_location' => 'temporary://',
    '#upload_validators' => array(
      'file_validate_extensions' => array('csv txt'),
      'file_validate_size' => array(5 * 1024 * 1024),
    ),
    '#required' => TRUE,
    '#weight' => 0,
  );
  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Upload and continue'),
    '#button_type' => 'primary',
  );
  $form['actions']['cancel'] = array(
    '#markup' => l(t('Cancel'), 'drop/crm/people'),
  );
  return $form;
}

/**
 * Builds the "match your columns" step.
 */
function _drop_crm_import_form_map($form, &$form_state) {
  $storage = $form_state['storage'];
  $headers = $storage['headers'];
  $mapping = isset($storage['mapping']) ? $storage['mapping'] : drop_crm_import_guess_mapping($headers);
  $saved = isset($storage['options']) ? $storage['options'] : array();

  $form['intro'] = array(
    '#markup' => '<p class="crm-import-intro">'
      . t('Match each column of <strong>@file</strong> (@count rows) to a CRM field. The matches are guessed from the column names; change any that are wrong.', array(
        '@file' => $storage['filename'],
        '@count' => number_format($storage['total']),
      ))
      . '</p>',
    '#weight' => -10,
  );

  $select_options = array('' => t("— Don't import —")) + drop_crm_import_targets();

  $form['map'] = array(
    '#tree' => TRUE,
    '#weight' => 0,
    '#prefix' => '<table class="crm-import-map"><thead><tr><th>' . t('Column in your file') . '</th><th>' . t('Examples') . '</th><th>' . t('Import it as') . '</th></tr></thead><tbody>',
    '#suffix' => '</tbody></table>',
  );
  foreach ($headers as $i => $header) {
    $examples = array();
    foreach ($storage['samples'] as $sample_row) {
      $cell = isset($sample_row[$i]) ? trim($sample_row[$i]) : '';
      if ($cell !== '') {
        $examples[] = check_plain(truncate_utf8($cell, 28, FALSE, TRUE));
      }
    }
    $form['map'][$i] = array(
      '#type' => 'select',
      '#title' => t('Import "@column" as', array('@column' => $header)),
      '#title_display' => 'invisible',
      '#options' => $select_options,
      '#default_value' => isset($mapping[$i]) ? $mapping[$i] : '',
      '#prefix' => '<tr><td class="crm-import-column">' . check_plain($header) . '</td>'
        . '<td class="crm-import-examples">' . implode('<br />', $examples) . '</td><td>',
      '#suffix' => '</td></tr>',
    );
  }

  // Options. Short related fields share a row.
  $form['row_kind'] = array(
    '#type' => 'container',
    '#attributes' => array('class' => array('drop-form-row')),
    '#weight' => 10,
  );
  $form['row_kind']['kind'] = array(
    '#type' => 'select',
    '#title' => t('Each row is a'),
    '#options' => array(
      'crm_person' => t('Person'),
      'crm_organization' => t('Organization'),
      'crm_household' => t('Household'),
    ),
    '#default_value' => isset($saved['kind']) ? $saved['kind'] : 'crm_person',
  );
  $form['row_kind']['duplicates'] = array(
    '#type' => 'radios',
    '#title' => t('A row whose email is already in the CRM'),
    '#options' => array(
      'skip' => t('Skip it (recommended)'),
      'create' => t('Add it anyway'),
    ),
    '#default_value' => isset($saved['duplicates']) ? $saved['duplicates'] : 'skip',
  );

  $form['row_kind']['date_order'] = array(
    '#type' => 'select',
    '#title' => t('Dates in the file are'),
    '#options' => array(
      'mdy' => t('Month/day/year (09/17/1979)'),
      'dmy' => t('Day/month/year (17/09/1979)'),
    ),
    '#default_value' => isset($saved['date_order']) ? $saved['date_order'] : drop_crm_import_guess_date_order($storage['path'], $storage['delimiter'], $mapping),
    '#description' => t('Used for a Birthday column.'),
  );

  $groups = array('' => t('— None —'));
  if (taxonomy_vocabulary_machine_name_load('crm_groups')) {
    foreach (taxonomy_get_tree('crm_groups') as $term) {
      $groups[$term->name] = $term->name;
    }
  }
  $form['row_tags'] = array(
    '#type' => 'container',
    '#attributes' => array('class' => array('drop-form-row')),
    '#weight' => 11,
  );
  $form['row_tags']['tags'] = array(
    '#type' => 'textfield',
    '#title' => t('Add tags to every contact'),
    '#default_value' => isset($saved['tags_text']) ? $saved['tags_text'] : '',
    '#size' => 40,
    '#maxlength' => 255,
    '#autocomplete_path' => 'taxonomy/autocomplete/field_drop_tags',
    '#description' => t('Optional. Separate with commas. A tag that does not exist yet is created.'),
  );
  $form['row_tags']['group'] = array(
    '#type' => 'select',
    '#title' => t('Add to group'),
    '#options' => $groups,
    '#default_value' => isset($saved['group']) ? $saved['group'] : '',
  );

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Preview'),
    '#button_type' => 'primary',
  );
  $form['actions']['restart'] = array(
    '#type' => 'submit',
    '#value' => t('Start over'),
    '#attributes' => array('class' => array('button-secondary')),
    '#limit_validation_errors' => array(),
    '#submit' => array('drop_crm_import_form_restart'),
  );
  $form['actions']['cancel'] = array(
    '#markup' => l(t('Cancel'), 'drop/crm/people'),
  );
  return $form;
}

/**
 * Builds the preview step.
 */
function _drop_crm_import_form_preview($form, &$form_state) {
  $storage = $form_state['storage'];
  $summary = $storage['summary'];
  $options = $storage['options'];
  $kinds = array(
    'crm_person' => t('Person'),
    'crm_organization' => t('Organization'),
    'crm_household' => t('Household'),
  );

  $lines = array();
  $lines[] = '<li class="crm-import-ok"><strong>' . number_format($summary['ok']) . '</strong> ' . t('will be imported') . '</li>';
  if ($summary['warnings']) {
    $lines[] = '<li class="crm-import-warn">' . format_plural($summary['warnings'], '1 of them has something left out (shown below).', '@count of them have something left out.') . '</li>';
  }
  if ($summary['skipped']) {
    $lines[] = '<li class="crm-import-skip"><strong>' . number_format($summary['skipped']) . '</strong> ' . t('skipped: the email is already in the CRM or repeated in the file') . '</li>';
  }
  if ($summary['error']) {
    $lines[] = '<li class="crm-import-error"><strong>' . number_format($summary['error']) . '</strong> ' . t("can't be imported (no name)") . '</li>';
  }
  $form['summary'] = array(
    '#markup' => '<p class="crm-import-intro">' . t('Checked @total rows of <strong>@file</strong>. Nothing has been saved yet.', array(
        '@total' => number_format($summary['total']),
        '@file' => $storage['filename'],
      )) . '</p><ul class="crm-import-summary">' . implode('', $lines) . '</ul>',
    '#weight' => -10,
  );

  // Rows that look shifted: a value with a comma that was not put in quotes
  // pushes everything after it to the right.
  if (!empty($summary['shifted_rows'])) {
    $form['shifted'] = array(
      '#markup' => '<div class="crm-import-shifted"><strong>'
        . format_plural($summary['shifted_rows'], '1 row has data in a column with no name, or more values than there are column names.', '@count rows have data in a column with no name, or more values than there are column names.')
        . '</strong> '
        . t('This usually means a value containing a comma was not put in quotes, which pushes every column after it to the right. Look at the first rows below, and if they look wrong, fix the file where it came from (export it again, or put quotes around values that contain commas) before importing.')
        . (!empty($summary['unnamed']) ? ' ' . t('Columns without a name that hold data: @columns.', array('@columns' => implode(', ', $summary['unnamed']))) : '')
        . '</div>',
      '#weight' => -9,
    );
  }

  // The first rows as they will be saved.
  $rows = array();
  foreach ($summary['sample'] as $item) {
    $record = $item['record'];
    $phones = array();
    foreach ($record['phones'] as $phone) {
      $phones[] = check_plain($phone['value']);
    }
    $notes = array();
    foreach ($item['notes'] as $note) {
      $notes[] = check_plain($note);
    }
    $rows[] = array(
      'data' => array(
        $item['line'],
        check_plain(drop_crm_import_record_label($record)),
        check_plain($kinds[$record['kind']]),
        check_plain(implode(', ', $record['emails'])),
        implode(', ', $phones),
        check_plain($record['org']),
        implode(' ', $notes),
      ),
      'class' => array('crm-import-row-' . $item['status']),
    );
  }
  $form['sample'] = array(
    '#theme' => 'table',
    '#header' => array(t('Row'), t('Name'), t('Type'), t('Email'), t('Phone'), t('Organization'), t('Note')),
    '#rows' => $rows,
    '#attributes' => array('class' => array('crm-import-preview')),
    '#prefix' => '<h3 class="crm-import-heading">' . t('The first rows, as they will be saved') . '</h3>',
    '#weight' => 0,
  );

  if ($summary['issues']) {
    $issue_rows = array();
    foreach ($summary['issues'] as $issue) {
      $issue_rows[] = array($issue['line'], check_plain($issue['name']), check_plain($issue['reason']));
    }
    $not_imported = $summary['skipped'] + $summary['error'];
    $form['issues'] = array(
      '#theme' => 'table',
      '#header' => array(t('Row'), t('Name'), t('Why it will not be imported')),
      '#rows' => $issue_rows,
      '#attributes' => array('class' => array('crm-import-preview')),
      '#prefix' => '<h3 class="crm-import-heading">' . t('Rows that will not be imported') . '</h3>',
      '#suffix' => $not_imported > count($issue_rows)
        ? '<p class="crm-import-more">' . t('…and @count more. They are listed, and can be downloaded, after the import.', array('@count' => $not_imported - count($issue_rows))) . '</p>'
        : '',
      '#weight' => 1,
    );
  }

  // Values in a Prefix, Suffix or Gender column that are not on the field's
  // list of choices. Offer to add them; otherwise they are left out.
  if (!empty($summary['unknown'])) {
    $list_labels = array(
      'prefix' => t('Name prefix'),
      'suffix' => t('Name suffix'),
      'gender' => t('Gender'),
      'contact_type' => t('Contact type'),
    );
    $form['add_values'] = array(
      '#type' => 'container',
      '#tree' => TRUE,
      '#weight' => 1,
      '#attributes' => array('class' => array('crm-import-add-values')),
    );
    foreach ($summary['unknown'] as $target => $found) {
      $parts = array();
      foreach ($found as $item) {
        $parts[] = check_plain($item['text']) . ' (' . format_plural($item['rows'], '1 row', '@count rows') . ')';
      }
      $form['add_values'][$target] = array(
        '#type' => 'checkbox',
        '#title' => t('Add these to the @field choices: !values', array('@field' => $list_labels[$target], '!values' => implode(', ', $parts))),
        '#default_value' => 1,
        '#description' => t('They are not on the list yet. If you leave this off, those rows are imported without a @field.', array('@field' => backdrop_strtolower($list_labels[$target]))),
      );
    }
  }

  $extras = array();
  if ($options['tags']) {
    $extras[] = t('Tags added to every contact: @tags', array('@tags' => implode(', ', $options['tags'])));
  }
  if ($options['group'] !== '') {
    $extras[] = t('Group: @group', array('@group' => $options['group']));
  }
  if ($extras) {
    $form['extras'] = array(
      '#markup' => '<p class="crm-import-more">' . check_plain(implode(' · ', $extras)) . '</p>',
      '#weight' => 2,
    );
  }

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  if ($summary['ok'] > 0) {
    $form['actions']['submit'] = array(
      '#type' => 'submit',
      '#value' => format_plural($summary['ok'], 'Import 1 contact', 'Import @count contacts'),
      '#button_type' => 'primary',
    );
  }
  $form['actions']['back'] = array(
    '#type' => 'submit',
    '#value' => t('Back to matching columns'),
    '#attributes' => array('class' => array('button-secondary')),
    '#limit_validation_errors' => array(),
    '#submit' => array('drop_crm_import_form_back'),
  );
  $form['actions']['cancel'] = array(
    '#markup' => l(t('Cancel'), 'drop/crm/people'),
  );
  return $form;
}

/**
 * Validate handler for the import form.
 */
function drop_crm_import_form_validate($form, &$form_state) {
  $step = isset($form_state['storage']['step']) ? $form_state['storage']['step'] : 'upload';

  if ($step === 'upload') {
    $fid = isset($form_state['values']['csv_file']) ? (int) $form_state['values']['csv_file'] : 0;
    $file = $fid ? file_load($fid) : FALSE;
    if (!$file) {
      form_set_error('csv_file', t('Choose a CSV file.'));
      return;
    }
    $prepared = drop_crm_import_prepare_file(backdrop_realpath($file->uri));
    if (!$prepared) {
      form_set_error('csv_file', t('That file is empty or could not be read.'));
      return;
    }
    $headers = drop_crm_import_read_header($prepared['path'], $prepared['delimiter']);
    $total = drop_crm_import_count_rows($prepared['path'], $prepared['delimiter']);
    if (!$headers || $total === 0) {
      form_set_error('csv_file', t('The file needs a first row of column names and at least one row of contacts below it.'));
      file_unmanaged_delete($prepared['path']);
      return;
    }
    if ($total > DROP_CRM_IMPORT_MAX_ROWS) {
      form_set_error('csv_file', t('The file has @count rows; the most one import takes is @max. Split it into smaller files.', array(
        '@count' => number_format($total),
        '@max' => number_format(DROP_CRM_IMPORT_MAX_ROWS),
      )));
      file_unmanaged_delete($prepared['path']);
      return;
    }
    $form_state['storage']['prepared'] = array(
      'path' => $prepared['path'],
      'delimiter' => $prepared['delimiter'],
      'headers' => $headers,
      'total' => $total,
      'filename' => $file->filename,
      'samples' => array_values(drop_crm_import_read_rows($prepared['path'], $prepared['delimiter'], 0, 3)),
      'fid' => $fid,
    );
    return;
  }

  if ($step === 'map') {
    $mapping = isset($form_state['values']['map']) ? $form_state['values']['map'] : array();
    $labels = drop_crm_import_target_labels();
    $multi = drop_crm_import_multi_targets();
    $seen = array();
    $has_name = FALSE;
    foreach ($mapping as $target) {
      if (in_array($target, array('name', 'first', 'last'), TRUE)) {
        $has_name = TRUE;
      }
      if ($target !== '' && !in_array($target, $multi, TRUE)) {
        if (isset($seen[$target])) {
          form_set_error('map', t('"@field" is matched to more than one column. Choose it for one column only.', array('@field' => $labels[$target])));
          return;
        }
        $seen[$target] = TRUE;
      }
    }
    if (!$has_name) {
      form_set_error('map', t('Match at least one column to a name: Full name, First name or Last name.'));
    }
  }
}

/**
 * Submit handler for the import form.
 */
function drop_crm_import_form_submit($form, &$form_state) {
  $step = isset($form_state['storage']['step']) ? $form_state['storage']['step'] : 'upload';

  if ($step === 'upload') {
    $prepared = $form_state['storage']['prepared'];
    // The uploaded original is no longer needed; the clean copy is used.
    if (file_load($prepared['fid'])) {
      file_delete($prepared['fid']);
    }
    unset($prepared['fid']);
    $form_state['storage'] = $prepared + array('step' => 'map');
    $form_state['input'] = array();
    $form_state['rebuild'] = TRUE;
    return;
  }

  if ($step === 'map') {
    $storage = &$form_state['storage'];
    $values = $form_state['values'];
    $storage['mapping'] = array();
    foreach ($storage['headers'] as $i => $header) {
      $storage['mapping'][$i] = isset($values['map'][$i]) ? $values['map'][$i] : '';
    }
    $tags_text = trim($values['tags']);
    $storage['options'] = array(
      'kind' => $values['kind'],
      'duplicates' => $values['duplicates'],
      'date_order' => $values['date_order'],
      'tags_text' => $tags_text,
      'tags' => _drop_crm_import_unique_names(_drop_crm_import_split_cell($tags_text, '/,/')),
      'group' => (string) $values['group'],
    );
    $storage['summary'] = drop_crm_import_analyze($storage['path'], $storage['delimiter'], $storage['mapping'], $storage['options']);
    $storage['step'] = 'preview';
    $form_state['input'] = array();
    $form_state['rebuild'] = TRUE;
    return;
  }

  // Preview: start the import. Values the person chose to add go on the
  // lists first, so the rows that use them are recognized.
  $storage = $form_state['storage'];
  if (!empty($form_state['values']['add_values'])) {
    foreach ($form_state['values']['add_values'] as $target => $add) {
      if ($add && !empty($storage['summary']['unknown'][$target])) {
        $texts = array();
        foreach ($storage['summary']['unknown'][$target] as $item) {
          $texts[] = $item['text'];
        }
        $count = drop_crm_import_add_list_values($target, $texts);
        if ($count) {
          backdrop_set_message(format_plural($count, 'Added 1 value to the choices.', 'Added @count values to the choices.'));
        }
      }
    }
  }
  $import_id = drop_crm_import_start($storage['filename'], $storage['path'], $storage['delimiter'], $storage['headers'], $storage['total'], $storage['mapping'], $storage['options']);
  $form_state['storage'] = array();
  $form_state['redirect'] = 'drop/crm/import/' . $import_id;
}

/**
 * Submit handler: back from the preview to the column matching.
 */
function drop_crm_import_form_back($form, &$form_state) {
  $form_state['storage']['step'] = 'map';
  $form_state['input'] = array();
  $form_state['rebuild'] = TRUE;
}

/**
 * Submit handler: throw the upload away and start again.
 */
function drop_crm_import_form_restart($form, &$form_state) {
  if (!empty($form_state['storage']['path'])) {
    file_unmanaged_delete($form_state['storage']['path']);
  }
  $form_state['storage'] = array();
  $form_state['input'] = array();
  $form_state['rebuild'] = TRUE;
}

// ---------------------------------------------------------------------------
// Imports so far, and one import's results
// ---------------------------------------------------------------------------

/**
 * Loads an import.
 *
 * @param int $import_id
 *   The import id.
 *
 * @return object|false
 *   The {crm_import} row with 'headers' decoded, or FALSE.
 */
function drop_crm_import_load($import_id) {
  $import = db_query('SELECT * FROM {crm_import} WHERE import_id = :id', array(':id' => (int) $import_id))->fetchObject();
  if ($import) {
    $import->headers = $import->headers ? backdrop_json_decode($import->headers) : array();
  }
  return $import;
}

/**
 * Counts an import's rows by result.
 *
 * @return array
 *   Result (created, org, term, skipped, error) => count; all five present.
 */
function drop_crm_import_counts($import_id) {
  $counts = array('created' => 0, 'org' => 0, 'term' => 0, 'activity' => 0, 'skipped' => 0, 'error' => 0);
  $result = db_query('SELECT result, COUNT(*) AS c FROM {crm_import_row} WHERE import_id = :id GROUP BY result', array(':id' => $import_id));
  foreach ($result as $r) {
    $counts[$r->result] = (int) $r->c;
  }
  return $counts;
}

/**
 * Returns the table of imports done so far, newest first.
 *
 * @return array
 *   A render array; empty when there are no imports.
 */
function drop_crm_import_history() {
  $imports = db_query('SELECT * FROM {crm_import} ORDER BY import_id DESC LIMIT 15')->fetchAll();
  if (!$imports) {
    return array();
  }
  $accounts = user_load_multiple(array_unique(array_map(function ($i) {
    return (int) $i->uid;
  }, $imports)));
  $status_labels = array('running' => t('Not finished'), 'done' => t('Done'), 'undone' => t('Undone'));

  $rows = array();
  foreach ($imports as $import) {
    $counts = drop_crm_import_counts($import->import_id);
    $rows[] = array(
      format_date($import->created, 'short'),
      l($import->filename, 'drop/crm/import/' . $import->import_id),
      isset($accounts[$import->uid]) ? check_plain(user_format_name($accounts[$import->uid])) : '',
      $counts['created'],
      $counts['skipped'],
      $counts['error'],
      isset($status_labels[$import->status]) ? $status_labels[$import->status] : check_plain($import->status),
    );
  }
  return array(
    '#theme' => 'table',
    '#header' => array(t('Date'), t('File'), t('By'), t('Created'), t('Skipped'), t('Failed'), t('Status')),
    '#rows' => $rows,
    '#attributes' => array('class' => array('crm-import-history')),
    '#prefix' => '<h3 class="crm-import-heading">' . t('Earlier imports') . '</h3>',
    '#weight' => 50,
  );
}

/**
 * Page callback: the results of one import.
 *
 * @param int $import_id
 *   The import id.
 */
function drop_crm_import_results_page($import_id) {
  $import = drop_crm_import_load($import_id);
  if (!$import) {
    return MENU_NOT_FOUND;
  }
  _drop_crm_import_page_setup(t('Import of @file', array('@file' => $import->filename)), array());
  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(t('CRM'), 'drop/crm'),
    l(t('Import contacts'), 'drop/crm/import'),
  ));
  $counts = drop_crm_import_counts($import->import_id);

  $page = array();
  $page['#attached']['css'][] = backdrop_get_path('module', 'drop_crm') . '/drop_crm.import.css';

  // One line that says what happened.
  $parts = array();
  $parts[] = '<li class="crm-import-ok"><strong>' . number_format($counts['created']) . '</strong> ' . format_plural($counts['created'], 'contact created', 'contacts created') . '</li>';
  if ($counts['org']) {
    $parts[] = '<li>' . format_plural($counts['org'], '1 organization created for a Company column', '@count organizations created for a Company column') . '</li>';
  }
  if ($counts['activity']) {
    $parts[] = '<li>' . format_plural($counts['activity'], '1 note added to a contact', '@count notes added to contacts') . '</li>';
  }
  if ($counts['term']) {
    $parts[] = '<li>' . format_plural($counts['term'], '1 new tag or group created', '@count new tags or groups created') . '</li>';
  }
  if ($counts['skipped']) {
    $parts[] = '<li class="crm-import-skip"><strong>' . number_format($counts['skipped']) . '</strong> ' . t('skipped') . '</li>';
  }
  if ($counts['error']) {
    $parts[] = '<li class="crm-import-error"><strong>' . number_format($counts['error']) . '</strong> ' . t('failed') . '</li>';
  }
  $status = '';
  if ($import->status === 'undone') {
    $status = '<p class="crm-import-more">' . t('This import was undone on @date. Its contacts were removed.', array('@date' => format_date($import->undone, 'short'))) . '</p>';
  }
  elseif ($import->status === 'running') {
    $status = '<p class="crm-import-more">' . t('This import did not finish. The contacts saved so far can be removed with Undo.') . '</p>';
  }
  $page['summary'] = array(
    '#markup' => '<ul class="crm-import-summary">' . implode('', $parts) . '</ul>' . $status,
    '#weight' => 0,
  );

  // Actions.
  $actions = array();
  if ($counts['created'] && $import->status !== 'undone') {
    $actions[] = l(t('View people'), 'drop/crm/people');
  }
  if ($counts['skipped'] + $counts['error']) {
    $actions[] = l(t('Download the rows that were not imported (CSV)'), 'drop/crm/import/' . $import->import_id . '/not-imported');
  }
  if ($counts['created'] && $import->status !== 'undone') {
    $actions[] = l(t('Undo this import'), 'drop/crm/import/' . $import->import_id . '/undo', array('attributes' => array('class' => array('crm-import-undo'))));
  }
  $actions[] = l(t('Import another file'), 'drop/crm/import');
  $page['actions'] = array(
    '#markup' => drop_suite_page_actions($actions),
    '#weight' => 1,
  );

  // Rows that were skipped or failed, and created rows with a warning.
  $problem_rows = array();
  $result = db_query("SELECT line, result, message, data FROM {crm_import_row} WHERE import_id = :id AND (result IN ('skipped', 'error') OR (result = 'created' AND message <> '')) ORDER BY line LIMIT 100", array(':id' => $import->import_id));
  $labels = array('skipped' => t('Skipped'), 'error' => t('Failed'), 'created' => t('Imported, with a note'));
  foreach ($result as $r) {
    $problem_rows[] = array(
      'data' => array($r->line, $labels[$r->result], check_plain($r->message)),
      'class' => array('crm-import-row-' . ($r->result === 'created' ? 'ok' : $r->result)),
    );
  }
  if ($problem_rows) {
    $page['problems'] = array(
      '#theme' => 'table',
      '#header' => array(t('Row'), t('Result'), t('Why')),
      '#rows' => $problem_rows,
      '#attributes' => array('class' => array('crm-import-preview')),
      '#prefix' => '<h3 class="crm-import-heading">' . t('Rows to look at') . '</h3>',
      '#suffix' => count($problem_rows) >= 100 ? '<p class="crm-import-more">' . t('Only the first 100 are shown.') . '</p>' : '',
      '#weight' => 2,
    );
  }

  // A few of the contacts that were created.
  if ($counts['created'] && $import->status !== 'undone') {
    $names = db_query("SELECT c.cid, c.name FROM {crm_import_row} r INNER JOIN {crm_contact} c ON c.cid = r.cid WHERE r.import_id = :id AND r.result = 'created' ORDER BY r.line LIMIT 25", array(':id' => $import->import_id))->fetchAll();
    $links = array();
    foreach ($names as $n) {
      $links[] = l($n->name, 'drop/crm/contact/' . $n->cid);
    }
    $page['created'] = array(
      '#markup' => '<h3 class="crm-import-heading">' . t('Created') . '</h3><p class="crm-import-created">' . implode(' · ', $links)
        . ($counts['created'] > count($links) ? ' · ' . t('and @count more', array('@count' => $counts['created'] - count($links))) : '') . '</p>',
      '#weight' => 3,
    );
  }
  return $page;
}

/**
 * Page callback: downloads the skipped and failed rows as a CSV file.
 *
 * The file has the original columns plus a last column that says why the row
 * was not imported, so it can be fixed and imported again.
 *
 * @param int $import_id
 *   The import id.
 */
function drop_crm_import_not_imported_download($import_id) {
  $import = drop_crm_import_load($import_id);
  if (!$import) {
    return MENU_NOT_FOUND;
  }
  $base = preg_replace('/\.[A-Za-z0-9]+$/', '', $import->filename);
  $base = preg_replace('/[^A-Za-z0-9._-]+/', '-', $base);
  backdrop_add_http_header('Content-Type', 'text/csv; charset=utf-8');
  backdrop_add_http_header('Content-Disposition', 'attachment; filename="' . $base . '-not-imported.csv"');
  backdrop_send_headers();

  $out = fopen('php://output', 'w');
  fwrite($out, "\xEF\xBB\xBF");
  fputcsv($out, array_merge($import->headers, array((string) t('Why it was not imported'))), ',', '"', '\\');
  $result = db_query("SELECT message, data FROM {crm_import_row} WHERE import_id = :id AND result IN ('skipped', 'error') ORDER BY line", array(':id' => $import->import_id));
  foreach ($result as $r) {
    $cells = $r->data ? backdrop_json_decode($r->data) : array();
    $cells = array_pad($cells, count($import->headers), '');
    $cells[] = $r->message;
    fputcsv($out, $cells, ',', '"', '\\');
  }
  fclose($out);
  backdrop_exit();
}

// ---------------------------------------------------------------------------
// Undo
// ---------------------------------------------------------------------------

/**
 * Form builder: asks before removing what an import created.
 */
function drop_crm_import_undo_form($form, &$form_state, $import_id) {
  $import = drop_crm_import_load($import_id);
  if (!$import || $import->status === 'undone') {
    backdrop_set_message(t('That import was already undone, or does not exist.'), 'warning');
    backdrop_goto('drop/crm/import');
  }
  $counts = drop_crm_import_counts($import->import_id);
  _drop_crm_import_page_setup(t('Undo this import'));
  $form['#import_id'] = $import->import_id;
  $form['#attached']['css'][] = backdrop_get_path('module', 'drop_crm') . '/drop_crm.import.css';
  return confirm_form(
    $form,
    t('Remove the @count contacts created from @file?', array('@count' => number_format($counts['created']), '@file' => $import->filename)),
    'drop/crm/import/' . $import->import_id,
    t('They are deleted with their email addresses, phone numbers and addresses, and so are the organizations this import created if nothing else uses them. Contacts that were already in the CRM are not touched. Tags and groups the import created, and choices it added to the Name prefix, Name suffix or Gender lists, stay. This cannot be undone.'),
    t('Remove them'),
    t('Cancel')
  );
}

/**
 * Submit handler: removes the created contacts in batches.
 */
function drop_crm_import_undo_form_submit($form, &$form_state) {
  $import_id = $form['#import_id'];
  $contacts = db_query("SELECT cid FROM {crm_import_row} WHERE import_id = :id AND result = 'created'", array(':id' => $import_id))->fetchCol();
  $batch = array(
    'title' => t('Removing imported contacts'),
    'operations' => array(),
    'finished' => 'drop_crm_import_undo_finished',
    'file' => backdrop_get_path('module', 'drop_crm') . '/drop_crm.import.inc',
  );
  // The notes first: they point at the contacts.
  $batch['operations'][] = array('drop_crm_import_undo_activities_op', array($import_id));
  foreach (array_chunk($contacts, 50) as $chunk) {
    $batch['operations'][] = array('drop_crm_import_undo_batch_op', array($import_id, $chunk, count($contacts)));
  }
  // The organizations go last, once the people that pointed at them are gone.
  $batch['operations'][] = array('drop_crm_import_undo_orgs_op', array($import_id));
  batch_set($batch);
  $form_state['redirect'] = 'drop/crm/import/' . $import_id;
}

/**
 * Batch operation: deletes contacts and their contact methods.
 */
function drop_crm_import_undo_batch_op($import_id, array $cids, $total, &$context) {
  if (!isset($context['results']['import_id'])) {
    $context['results'] = array('import_id' => $import_id, 'removed' => 0);
  }
  _drop_crm_import_delete_contacts($cids);
  $context['results']['removed'] += count($cids);
  $context['message'] = t('Removed @done of @total...', array('@done' => $context['results']['removed'], '@total' => $total));
}

/**
 * Batch operation: deletes the notes this import added to contacts.
 */
function drop_crm_import_undo_activities_op($import_id, &$context) {
  if (!isset($context['results']['import_id'])) {
    $context['results'] = array('import_id' => $import_id, 'removed' => 0);
  }
  $aids = db_query("SELECT cid FROM {crm_import_row} WHERE import_id = :id AND result = 'activity'", array(':id' => $import_id))->fetchCol();
  if ($aids) {
    entity_delete_multiple('crm_activity', array_map('intval', $aids));
  }
}

/**
 * Batch operation: deletes the organizations this import created, unless
 * another contact has been linked to them since.
 */
function drop_crm_import_undo_orgs_op($import_id, &$context) {
  if (!isset($context['results']['import_id'])) {
    $context['results'] = array('import_id' => $import_id, 'removed' => 0);
  }
  $orgs = db_query("SELECT cid FROM {crm_import_row} WHERE import_id = :id AND result = 'org'", array(':id' => $import_id))->fetchCol();
  $remove = array();
  foreach ($orgs as $cid) {
    $used = db_table_exists('field_data_field_crm_employer') && db_query('SELECT COUNT(*) FROM {field_data_field_crm_employer} WHERE field_crm_employer_target_id = :cid', array(':cid' => $cid))->fetchField();
    if (!$used) {
      $remove[] = (int) $cid;
    }
  }
  _drop_crm_import_delete_contacts($remove);
}

/**
 * Deletes contacts with their contact methods.
 *
 * @param array $cids
 *   Contact ids; ones that no longer exist are ignored.
 */
function _drop_crm_import_delete_contacts(array $cids) {
  if (!$cids) {
    return;
  }
  $cmids = db_query('SELECT cmid FROM {crm_contact_method} WHERE cid IN (:cids)', array(':cids' => $cids))->fetchCol();
  if ($cmids) {
    entity_delete_multiple('crm_contact_method', $cmids);
  }
  $existing = db_query('SELECT cid FROM {crm_contact} WHERE cid IN (:cids)', array(':cids' => $cids))->fetchCol();
  if ($existing) {
    entity_delete_multiple('crm_contact', $existing);
  }
}

/**
 * Batch finished callback for Undo.
 */
function drop_crm_import_undo_finished($success, $results, $operations) {
  if (empty($results['import_id'])) {
    backdrop_set_message(t('Nothing was removed.'), 'warning');
    return;
  }
  db_update('crm_import')
    ->fields(array('status' => 'undone', 'undone' => REQUEST_TIME))
    ->condition('import_id', $results['import_id'])
    ->execute();
  backdrop_set_message($success
    ? t('Removed the contacts created by this import.')
    : t('Something went wrong while removing the contacts. Run Undo again to finish.'), $success ? 'status' : 'error');
}
