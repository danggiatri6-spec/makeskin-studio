#include "uv/TextureLayoutProfile.h"

#include <cassert>
#include <iostream>

int main()
{
    using namespace makeskin;
    QString error;

    auto single = TextureLayoutProfile::singleAtlas(QSize(2048, 2048));
    assert(single.validate(&error));
    assert(single.targets.size() == 1);
    assert(single.target(QStringLiteral("atlas")) != nullptr);

    auto split = TextureLayoutProfile::splitHeadBody(QSize(2048, 2048), QSize(1024, 2048));
    assert(split.validate(&error));
    assert(split.targets.size() == 2);
    assert(split.target(QStringLiteral("head"))->resolution == QSize(2048, 2048));
    assert(split.target(QStringLiteral("body"))->resolution == QSize(1024, 2048));

    split.targets.removeLast();
    assert(!split.validate(&error));
    assert(!error.isEmpty());

    auto invalid = TextureLayoutProfile::singleAtlas(QSize(8, 8));
    assert(!invalid.validate(&error));

    std::cout << "TextureLayoutProfile tests passed\n";
    return 0;
}
