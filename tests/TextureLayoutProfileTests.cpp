#include "uv/TextureLayoutProfile.h"
#define CHECK(condition) do { if (!(condition)) return 1; } while (false)


#include <iostream>

int main()
{
    using namespace makeskin;
    QString error;

    auto single = TextureLayoutProfile::singleAtlas(QSize(2048, 2048));
    CHECK(single.validate(&error));
    CHECK(single.targets.size() == 1);
    CHECK(single.target(QStringLiteral("atlas")) != nullptr);

    auto split = TextureLayoutProfile::splitHeadBody(QSize(2048, 2048), QSize(1024, 2048));
    CHECK(split.validate(&error));
    CHECK(split.targets.size() == 2);
    CHECK(split.target(QStringLiteral("head"))->resolution == QSize(2048, 2048));
    CHECK(split.target(QStringLiteral("body"))->resolution == QSize(1024, 2048));

    split.targets.removeLast();
    CHECK(!split.validate(&error));
    CHECK(!error.isEmpty());

    auto invalid = TextureLayoutProfile::singleAtlas(QSize(8, 8));
    CHECK(!invalid.validate(&error));

    std::cout << "TextureLayoutProfile tests passed\n";
    return 0;
}
