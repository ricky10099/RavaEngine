#include "ravapch.h"

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/RenderSystem/ModelRenderSystem.h"
#include "Rava/Resources/MeshModel.h"
#include "Rava/Scene/Components.h"

namespace Vulkan {
struct EntityPushConstantData {
	glm::mat4 modelMatrix{1.f};
	glm::mat3x4 normalMatrix{1.f};  // a mat3 in the shader, where each column takes the space of a vec4
	glm::vec4 color{1.f};
};
static_assert(sizeof(EntityPushConstantData) <= 128, "Not every GPU has more space for push constants");

ModelRenderSystem::ModelRenderSystem(
	VkRenderPass renderPass, VkRenderPass shadowRenderPass, std::vector<VkDescriptorSetLayout> globalSetLayout
) {
	CreatePipelineLayout(globalSetLayout);
	CreatePipeline(renderPass);
	CreateShadowPipeline(shadowRenderPass);
}

ModelRenderSystem::~ModelRenderSystem() {
	vkDestroyPipelineLayout(VKContext->GetLogicalDevice(), m_pipelineLayout, nullptr);
}

void ModelRenderSystem::CreatePipelineLayout(std::vector<VkDescriptorSetLayout> globalSetLayout) {
	VkPushConstantRange pushConstantRange{};
	pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	pushConstantRange.offset     = 0;
	pushConstantRange.size       = sizeof(EntityPushConstantData);

	// std::vector<VkDescriptorSetLayout> descriptorSetLayouts{ globalSetLayout };

	VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
	pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount         = static_cast<u32>(globalSetLayout.size());
	pipelineLayoutInfo.pSetLayouts            = globalSetLayout.data();
	pipelineLayoutInfo.pushConstantRangeCount = 1;
	pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

	VkResult result = vkCreatePipelineLayout(VKContext->GetLogicalDevice(), &pipelineLayoutInfo, nullptr, &m_pipelineLayout);
	VK_CHECK(result, "Failed to Create Pipeline Layout!");
}

void ModelRenderSystem::CreatePipeline(VkRenderPass renderPass) {
	ENGINE_ASSERT(m_pipelineLayout != nullptr, "Cannot Create Pipeline before Pipeline Layout!");

	PipelineConfig pipelineConfig{};
	Pipeline::DefaultPipelineConfig(pipelineConfig);
	pipelineConfig.renderPass     = renderPass;
	pipelineConfig.pipelineLayout = m_pipelineLayout;
	m_pipeline = std::make_unique<Pipeline>("Shaders/Model.vert.spv", "Shaders/Model.frag.spv", pipelineConfig);
}

void ModelRenderSystem::CreateShadowPipeline(VkRenderPass renderPass) {
	PipelineConfig pipelineConfig{};
	Pipeline::ShadowPipelineConfig(pipelineConfig);
	pipelineConfig.renderPass     = renderPass;
	pipelineConfig.pipelineLayout = m_pipelineLayout;
	m_shadowPipeline = std::make_unique<Pipeline>("Shaders/Model.vert.spv", "Shaders/Shadow.frag.spv", pipelineConfig);
}

void ModelRenderSystem::Render(FrameInfo& frameInfo, entt::registry& registry) {
	m_pipeline->Bind(frameInfo.commandBuffer);
	DrawModels(frameInfo, registry);
}

void ModelRenderSystem::RenderShadow(FrameInfo& frameInfo, entt::registry& registry) {
	m_shadowPipeline->Bind(frameInfo.commandBuffer);
	DrawModels(frameInfo, registry);
}

void ModelRenderSystem::DrawModels(FrameInfo& frameInfo, entt::registry& registry) {
	auto view2 = registry.view<Rava::Component::Model, Rava::Component::Transform>();
	for (auto entity : view2) {
		auto& mesh = view2.get<Rava::Component::Model>(entity);

		if (mesh.model == nullptr) {
			continue;
		}
		// ModelAnimationSystem draws the animated models
		if (registry.all_of<Rava::Component::Animation>(entity) && mesh.HasSkeleton()) {
			continue;
		}
		EntityPushConstantData push{};
		push.modelMatrix  = Rava::Component::GetWorldMatrix(registry, entity) * mesh.offset.GetTransform();
		push.normalMatrix = glm::mat3x4(glm::transpose(glm::inverse(glm::mat3(push.modelMatrix))));
		push.color        = mesh.color;

		vkCmdPushConstants(
			frameInfo.commandBuffer,
			m_pipelineLayout,
			VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
			0,
			sizeof(EntityPushConstantData),
			&push
		);

		mesh.model.get()->Bind(frameInfo.commandBuffer);
		mesh.model.get()->Draw(frameInfo, m_pipelineLayout);
	}
}
}  // namespace Vulkan
