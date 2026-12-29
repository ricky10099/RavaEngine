#include "ravapch.h"

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/RenderSystem/ModelAnimationSystem.h"
#include "Rava/Resources/MeshModel.h"
#include "Rava/Scene/Components.h"

namespace Vulkan {
ModelAnimationSystem::ModelAnimationSystem(
	VkRenderPass renderPass, VkRenderPass shadowRenderPass, std::vector<VkDescriptorSetLayout>& globalSetLayout
) {
	CreatePipelineLayout(globalSetLayout);
	CreatePipeline(renderPass);
	CreateShadowPipeline(shadowRenderPass);
}

ModelAnimationSystem::~ModelAnimationSystem() {
	vkDestroyPipelineLayout(VKContext->GetLogicalDevice(), m_pipelineLayout, nullptr);
}

void ModelAnimationSystem::CreatePipelineLayout(std::vector<VkDescriptorSetLayout>& globalSetLayout) {
	VkPushConstantRange pushConstantRange{};
	pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	pushConstantRange.offset     = 0;
	pushConstantRange.size       = sizeof(Rava::EntityPushConstantData);

	VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
	pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount         = static_cast<u32>(globalSetLayout.size());
	pipelineLayoutInfo.pSetLayouts            = globalSetLayout.data();
	pipelineLayoutInfo.pushConstantRangeCount = 1;
	pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

	VkResult result = vkCreatePipelineLayout(VKContext->GetLogicalDevice(), &pipelineLayoutInfo, nullptr, &m_pipelineLayout);
	VK_CHECK(result, "Failed to Create Pipeline Layout!");
}

void ModelAnimationSystem::CreatePipeline(VkRenderPass renderPass) {
	ENGINE_ASSERT(m_pipelineLayout != nullptr, "Cannot Create Pipeline before Pipeline Layout!");

	PipelineConfig pipelineConfig{};
	Pipeline::DefaultPipelineConfig(pipelineConfig);
	pipelineConfig.renderPass     = renderPass;
	pipelineConfig.pipelineLayout = m_pipelineLayout;
	m_pipeline = std::make_unique<Pipeline>("Shaders/ModelAnimation.vert.spv", "Shaders/Model.frag.spv", pipelineConfig);
}

void ModelAnimationSystem::CreateShadowPipeline(VkRenderPass renderPass) {
	PipelineConfig pipelineConfig{};
	Pipeline::ShadowPipelineConfig(pipelineConfig);
	pipelineConfig.renderPass     = renderPass;
	pipelineConfig.pipelineLayout = m_pipelineLayout;
	m_shadowPipeline = std::make_unique<Pipeline>("Shaders/ModelAnimation.vert.spv", "Shaders/Shadow.frag.spv", pipelineConfig);
}

void ModelAnimationSystem::Render(FrameInfo& frameInfo, entt::registry& registry) {
	m_pipeline->Bind(frameInfo.commandBuffer);
	DrawModels(frameInfo, registry);
}

void ModelAnimationSystem::RenderShadow(FrameInfo& frameInfo, entt::registry& registry) {
	m_shadowPipeline->Bind(frameInfo.commandBuffer);
	DrawModels(frameInfo, registry);
}

void ModelAnimationSystem::DrawModels(FrameInfo& frameInfo, entt::registry& registry) {
	auto view2 = registry.view<Rava::Component::Model, Rava::Component::Transform, Rava::Component::Animation>();
	for (auto entity : view2) {
		auto& mesh = view2.get<Rava::Component::Model>(entity);

		// ModelRenderSystem draws the models without skeleton
		if (!mesh.HasSkeleton()) {
			continue;
		}
		Rava::EntityPushConstantData push{};
		push.modelMatrix  = Rava::Component::GetWorldMatrix(registry, entity) * mesh.offset.GetTransform();
		push.normalMatrix = glm::mat3x4(glm::transpose(glm::inverse(glm::mat3(push.modelMatrix))));

		auto* material = registry.try_get<Rava::Component::Material>(entity);
		auto* slots    = material ? &material->slots : nullptr;
		mesh.model.get()->Bind(frameInfo.commandBuffer);
		mesh.pose->Upload(frameInfo.frameIndex);
		mesh.model.get()->Draw(
			frameInfo, m_pipelineLayout, push, slots, mesh.pose->GetDescriptorSet(frameInfo.frameIndex)
		);
	}
}
}  // namespace Vulkan
