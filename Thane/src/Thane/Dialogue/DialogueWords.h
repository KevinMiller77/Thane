#pragma once

#include <Core/ThaneCommon.h>

namespace Thane {
    namespace LogStr {
        inline constexpr char NoSteps[]   = " needs a list of steps, each with a - in front of it";
        inline constexpr char NoAnswers[] = "Answers needs a list of them, each with a - in front of it";
    }

    Str( Parts    );
    Str( Start    );

    Str( By       );
    Str( Say      );
    Str( Answers  );
    Str( Then     );

    Str( ID       );
    Str( Text     );
    Str( Values   );

    Str( Set      );
    Str( Add      );
    Str( Send     );
    Str( Waits    );
    Str( Go       );
    Str( Visit    );
    Str( Dialogue );
    Str( Part     );
    Str( End      );

    Str( Notes    );
}
