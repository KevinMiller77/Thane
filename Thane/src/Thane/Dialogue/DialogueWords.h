#pragma once

#include <Core/ThaneCommon.h>

namespace Thane {
    namespace LogStr {
        inline constexpr char NoSteps[]   = " needs a list of steps, each with a - in front of it";
        inline constexpr char NoAnswers[] = "Answers needs a list of them, each with a - in front of it";
        inline constexpr char NoLists[]   = "OneOf needs a list of steps, or of lists of them";
        inline constexpr char NoSeconds[] = "Seconds needs a number above 0";
    }

    Str( Parts          );
    Str( Start          );
    Str( Speakers       );
    Str( RemembersLines );

    Str( Name     );
    Str( If       );
    Str( Once     );

    Str( By       );
    Str( Say      );
    Str( Answers  );
    Str( Seconds  );
    Str( Reason   );
    Str( Then     );
    Str( Else     );
    Str( OneOf    );
    Str( Pick     );

    Str( ID       );
    Str( Text     );
    Str( Values   );

    Str( Set      );
    Str( Add      );
    Str( Send     );
    Str( Waits    );
    Str( JumpTo   );
    Str( Visit    );
    Str( Dialogue );
    Str( Part     );
    Str( End      );

    Str( Notes    );
}
