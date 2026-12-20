<?php
/**
 * @file
 * Template for the Drop Suite app layout.
 *
 * An application frame for Drop Suite pages: a left rail for the Drop Suite
 * navigation, the page (section nav, tabs, title, content) in the middle and
 * an optional right sidebar. Both sidebars can be collapsed by the person
 * viewing the page (drop_suite.app.js). The site-wide "Navigation position"
 * setting (drop_suite.settings:nav_position) switches between the left rail
 * (drop-app--side) and a bar across the top (drop-app--top); the markup is
 * the same for both. The wrapper also carries the layout--drop-suite class,
 * so every Drop Suite page style applies here too.
 *
 * Regions:
 * - $content['header']:  Optional website header; empty by default.
 * - $content['rail']:    Drop Suite primary navigation.
 * - $content['top']:     Section nav, tabs, messages, page title, actions.
 * - $content['summary']: Full-width band above the columns (dashboards).
 * - $content['column_1'] to ['column_3']: Even columns below the summary.
 *   Empty columns are left out, so two filled columns share the width in
 *   halves and three in thirds.
 * - $content['content']: Main content.
 * - $content['sidebar']: Right sidebar (for example the Drop Docs book
 *   navigation).
 * - $content['bottom']:  Full-width region below the content.
 * - $content['footer']:  Optional footer.
 */
?>
<div class="layout--drop-app layout--drop-suite <?php print implode(' ', $classes); ?>"<?php print backdrop_attributes($attributes); ?>>
  <div id="skip-link">
    <a href="#main-content" class="element-invisible element-focusable"><?php print t('Skip to main content'); ?></a>
  </div>

  <?php if ($content['header']): ?>
    <header class="l-header" role="banner" aria-label="<?php print t('Site header'); ?>">
      <div class="l-header-inner">
        <?php print $content['header']; ?>
      </div>
    </header>
  <?php endif; ?>

  <div class="l-app">

    <?php if ($content['rail']): ?>
      <div class="l-rail" id="drop-app-rail">
        <div class="l-rail-inner">
          <?php print $content['rail']; ?>
        </div>
        <button type="button" class="drop-app-toggle drop-app-toggle--rail" data-drop-app-toggle="rail" aria-controls="drop-app-rail" aria-expanded="true" hidden>
          <span class="drop-app-toggle__icon" aria-hidden="true"></span>
          <span class="drop-app-toggle__label"><?php print t('Collapse menu'); ?></span>
        </button>
      </div>
    <?php endif; ?>

    <div class="l-wrapper">
      <div class="l-wrapper-inner">

        <?php if (!empty($content['messages'])): ?>
          <div class="l-messages">
            <?php print $content['messages']; ?>
          </div>
        <?php endif; ?>

        <?php if (!empty($content['top'])): ?>
          <div class="l-top">
            <?php print $content['top']; ?>
          </div>
        <?php endif; ?>

        <?php if ($tabs): ?>
          <div class="l-tabs"><?php print $tabs; ?></div>
        <?php endif; ?>

        <?php if ($action_links): ?>
          <div class="l-action-links"><?php print $action_links; ?></div>
        <?php endif; ?>

        <?php
          $columns = array();
          foreach (array('column_1', 'column_2', 'column_3') as $column) {
            if (!empty($content[$column])) {
              $columns[$column] = $content[$column];
            }
          }
        ?>
        <?php if (!empty($content['summary']) || $columns): ?>
          <div class="l-dashboard">
            <?php if (!empty($content['summary'])): ?>
              <div class="l-summary"><?php print $content['summary']; ?></div>
            <?php endif; ?>
            <?php if ($columns): ?>
              <div class="l-columns l-columns--<?php print count($columns); ?>">
                <?php foreach ($columns as $column => $column_content): ?>
                  <div class="l-column l-<?php print str_replace('_', '-', $column); ?>"><?php print $column_content; ?></div>
                <?php endforeach; ?>
              </div>
            <?php endif; ?>
          </div>
        <?php endif; ?>

        <div class="l-middle">
          <main class="l-content" role="main" aria-label="<?php print t('Main content'); ?>">
            <a id="main-content"></a>
            <?php print $content['content']; ?>
          </main>
          <?php if ($content['sidebar']): ?>
            <aside class="l-sidebar" id="drop-app-sidebar" aria-label="<?php print t('Sidebar'); ?>">
              <button type="button" class="drop-app-toggle drop-app-toggle--sidebar" data-drop-app-toggle="sidebar" aria-controls="drop-app-sidebar" aria-expanded="true" hidden>
                <span class="drop-app-toggle__icon" aria-hidden="true"></span>
                <span class="drop-app-toggle__label"><?php print t('Collapse sidebar'); ?></span>
              </button>
              <div class="l-sidebar-inner">
                <?php print $content['sidebar']; ?>
              </div>
            </aside>
          <?php endif; ?>
        </div>

        <?php if (!empty($content['bottom'])): ?>
          <div class="l-bottom">
            <?php print $content['bottom']; ?>
          </div>
        <?php endif; ?>

      </div>
    </div>

  </div>

  <?php if ($content['footer']): ?>
    <footer class="l-footer" role="contentinfo">
      <div class="l-footer-inner">
        <?php print $content['footer']; ?>
      </div>
    </footer>
  <?php endif; ?>

</div>
