/**
 * @file
 * Collapsible sidebars for the Drop Suite app layout.
 *
 * The left rail (Drop Suite nav) and the right sidebar each have a toggle
 * button. The state is kept per browser in localStorage, so a person's
 * choice follows them from page to page. Collapsed state is a class on
 * <html> (drop-rail-collapsed, drop-sidebar-collapsed); a small inline script
 * in the page head applies the saved state before the page is drawn, so the
 * layout doesn't jump. Without a saved choice the rail starts collapsed on
 * screens narrower than Backdrop.settings.dropSuiteApp.railBreakpoint.
 */
(function ($) {

  'use strict';

  var labels = {
    rail: {
      open: Backdrop.t('Collapse menu'),
      closed: Backdrop.t('Expand menu')
    },
    sidebar: {
      open: Backdrop.t('Collapse sidebar'),
      closed: Backdrop.t('Expand sidebar')
    }
  };

  /**
   * Reads a saved state: '1' collapsed, '0' open, null no choice yet.
   */
  function readState(name) {
    try {
      return window.localStorage.getItem('dropSuiteApp.' + name);
    }
    catch (e) {
      return null;
    }
  }

  /**
   * Saves a state; ignored when the browser blocks localStorage.
   */
  function saveState(name, collapsed) {
    try {
      window.localStorage.setItem('dropSuiteApp.' + name, collapsed ? '1' : '0');
    }
    catch (e) {
      // Private browsing or storage disabled: the choice lasts for this page.
    }
  }

  /**
   * Updates a toggle button's label and aria-expanded to match the state.
   */
  function syncButton($button, name, collapsed) {
    var text = collapsed ? labels[name].closed : labels[name].open;
    $button.attr('aria-expanded', collapsed ? 'false' : 'true');
    $button.attr('title', text);
    $button.find('.drop-app-toggle__label').text(text);
  }

  Backdrop.behaviors.dropSuiteApp = {
    attach: function (context) {
      var $html = $('html');
      $('[data-drop-app-toggle]', context).once('drop-app-toggle').each(function () {
        var $button = $(this);
        var name = $button.attr('data-drop-app-toggle');
        var cssClass = 'drop-' + name + '-collapsed';

        syncButton($button, name, $html.hasClass(cssClass));
        $button.prop('hidden', false);

        $button.on('click', function () {
          var collapsed = !$html.hasClass(cssClass);
          $html.toggleClass(cssClass, collapsed);
          saveState(name, collapsed);
          syncButton($button, name, collapsed);
        });
      });

      // Collapsed rail: show each link's name as a tooltip.
      $('.drop-app--side .l-rail .drop-nav a', context).once('drop-app-title').each(function () {
        var $link = $(this);
        if (!$link.attr('title')) {
          $link.attr('title', $.trim($link.find('.drop-nav-label').text()));
        }
      });
    }
  };

})(jQuery);
