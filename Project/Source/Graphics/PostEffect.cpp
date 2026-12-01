#include "PostEffect.hpp"

#include <SFML/Graphics/Shader.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/VertexArray.hpp>

void PostEffect::applyShader(const sf::Shader& shader, sf::RenderTarget& output)
{
	const auto& view = output.getView();
	const auto size = view.getSize();
	const auto origin = view.getCenter() - size / 2.f;

	sf::VertexArray vertices(sf::TrianglesStrip, 4);
	vertices[0] = sf::Vertex(origin, sf::Vector2f(0.f, 1.f));
	vertices[1] = sf::Vertex(origin + sf::Vector2f(size.x, 0.f), sf::Vector2f(1.f, 1.f));
	vertices[2] = sf::Vertex(origin + sf::Vector2f(0.f, size.y), sf::Vector2f(0.f, 0.f));
	vertices[3] = sf::Vertex(origin + size, sf::Vector2f(1.f, 0.f));

	sf::RenderStates states;
	states.shader = &shader;
	states.blendMode = sf::BlendNone;

	output.draw(vertices, states);
}

bool PostEffect::isSupported()
{
	return sf::Shader::isAvailable();
}
