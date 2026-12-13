// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The projects list's drag-time menu.
import { cssContractTests } from '../../helpers/cssContract.js';

cssContractTests({
  // js/ui/projects/list/dragMenu.js `.is-drag-hover`: a drag fires no :hover, so the hover look rides the drag hover too
  // (tests/ui/projects/list/dragMenuCss.test.js walks every hover rule for its twin).
  'projects drag menu: the drag hover plays what a real hover plays': [
    { why: 'the glass shimmer sweep: the drag hover sits in the :hover rule itself',
      match: /^\|(?=.*\.project-menu-item:hover::after)(?=.*\.project-menu-item\.is-drag-hover::after)/, has: { animation: /^ui-shimmer/ } },
    { why: 'the icon hover motion', match: /\.project-menu-item\.is-drag-hover[^,]*:is\(\.ic/, has: { '--ic-on': '1' } },
  ],
});
